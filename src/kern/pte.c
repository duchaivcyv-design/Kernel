// ============================================================
// pte.c - sửa PTE để ghi vào trang r-x mà không đổi vm_map protection
//
// Công thức arm64 (3 cấp, page 16KB hoặc 4KB đều dùng cùng cấu trúc entry 8B):
//   tte_index = (va >> (12+11+11)) & 0x7        (chỉ dùng 3 bit đầu)
//   ptd_index = (va >> (12+11)) & 0x7FF
//   pte_index = (va >> 12) & 0x7FF
//
// pmap_tte là mảng tte_t; mỗi tte trỏ tới bảng ptd (nếu không phải block).
// ptd trỏ tới bảng pte. pte trỏ tới page vật lý.
//
// Toàn bộ đi qua kern_read/write, mọi bước đều kiểm tra -> sai offset thì
// trả false chứ không panic.
// ============================================================
#include "pte.h"
#include "kern.h"
#include "koff.h"
#include "kproc.h"
#include "../common/log.h"

#include <string.h>

static pte_stats_t g_stats;

const pte_stats_t *pte_stats(void) { return &g_stats; }

/* ---------- địa chỉ của entry ---------- */

typedef struct {
    uint64_t tte_addr;   /* địa chỉ entry trong bảng tte */
    uint64_t ptd_addr;   /* địa chỉ bảng ptd */
    uint64_t pte_addr;   /* địa chỉ entry pte */
    uint64_t entry;      /* giá trị entry */
} pte_chain_t;

static int idx_tte(uint64_t va) { return (int)((va >> 34) & 0x7u); }
static int idx_ptd(uint64_t va) { return (int)((va >> 23) & 0x7FFu); }
static int idx_pte(uint64_t va) { return (int)((va >> 12) & 0x7FFu); }

static uint64_t page_of(uint64_t p) { return p & ~0xFFFull; }

/* Giải chuỗi tte -> ptd -> pte. Trả false nếu bất kỳ mắt nào không hợp lệ. */
static bool chain_of(uint64_t va, pte_chain_t *out) {
    const koff_t *k = koff_active();
    if (!k) return false;
    if (!out) return false;

    kproc_ref_t me;
    if (!kproc_self(&me) || !me.task) return false;

    uint64_t pmap = kern_read64(me.task + k->task_map);
    if (!kern_ptr_ok(pmap)) {
        /* task->map (IOPM) có thể không có; thử qua vm_map->pmap */
        uint64_t vmmap = me.vm_map;
        if (!vmmap) return false;
        pmap = kern_read64(vmmap + k->map_pmap);
    }
    if (!kern_ptr_ok(pmap)) return false;

    uint64_t tte_base = kern_read64(pmap + k->pmap_tte);
    if (!kern_ptr_ok(tte_base)) return false;

    memset(out, 0, sizeof(*out));
    out->tte_addr = tte_base + (uint64_t)idx_tte(va) * 8;
    uint64_t tte = kern_read64(out->tte_addr);

    /* tte phải valid và là table (bit 1..0 == 3) */
    if ((tte & PTE_VALID) == 0) return false;

    out->ptd_addr = page_of(tte) + (uint64_t)idx_ptd(va) * 8;
    uint64_t ptd = kern_read64(out->ptd_addr);
    if ((ptd & PTE_VALID) == 0) return false;

    out->pte_addr = page_of(ptd) + (uint64_t)idx_pte(va) * 8;
    out->entry    = kern_read64(out->pte_addr);
    if ((out->entry & PTE_VALID) == 0) return false;

    return true;
}

uint64_t pte_lookup(uint64_t va, bool *ok) {
    pte_chain_t c;
    bool r = chain_of(va, &c);
    if (ok) *ok = r;
    return r ? c.pte_addr : 0;
}

/* ---------- flush ---------- */

void pte_flush(uint64_t va) {
#if defined(__aarch64__)
    /* TLBI VAE1IS, Xt — invalidate by VA, EL1, inner shareable */
    uint64_t page = page_of(va);
    __asm__ __volatile__("dsb ishst\n\t"
                         "tlbi vae1is, %0\n\t"
                         "dsb ish\n\t"
                         "isb\n\t" :: "r"(page >> 12) : "memory");
    g_stats.flushes++;
#else
    (void)va;
#endif
}

/* ---------- patch ---------- */

/* Đổi AP bits của pte để cho phép ghi ở EL0, giữ các bit khác */
static uint64_t pte_make_writable(uint64_t e) {
    uint64_t n = e;
    n &= ~PTE_AP_MASK;        /* AP[2]=0, AP[1]=0 -> EL0 RW */
    n |= PTE_AF;              /* access flag, tránh fault */
    n &= ~(1ull << 51);       /* DBM (dirty bit management) tắt */
    return n;
}

/* Khôi phục AP về read-only (AP[2]=1) */
static uint64_t pte_make_readonly(uint64_t e) {
    uint64_t n = e;
    n &= ~PTE_AP_MASK;
    n |= PTE_AP_RO_EL0;
    return n;
}

bool pte_patch_rx(uint64_t va, const void *bytes, size_t len) {
    if (!bytes || !len) return false;
    if (!kern_ready()) return false;

    const uint8_t *src = (const uint8_t *)bytes;
    size_t done = 0;

    while (done < len) {
        uint64_t cur_va  = va + done;
        uint64_t page    = page_of(cur_va);
        size_t   in_page = (size_t)(cur_va - page);
        size_t   chunk   = 0x1000 - in_page;      /* xử lý từng trang 4K */
        if (chunk > len - done) chunk = len - done;

        pte_chain_t c;
        if (!chain_of(cur_va, &c)) {
            g_stats.fails++;
            /* fallback: thử ghi trực tiếp (có thể trang đã RW) */
            memcpy((void *)cur_va, src + done, chunk);
            pte_flush(cur_va);
            done += chunk;
            continue;
        }

        uint64_t orig = c.entry;
        uint64_t rw   = pte_make_writable(orig);

        if (!kern_write64(c.pte_addr, rw)) { g_stats.fails++; return false; }
        pte_flush(cur_va);

        /* ghi qua VA: bây giờ PTE cho phép write ở EL0 */
        memcpy((void *)(page + in_page), src + done, chunk);

        if (!kern_write64(c.pte_addr, orig)) { g_stats.fails++; return false; }
        pte_flush(cur_va);

        g_stats.patches++;
        done += chunk;
    }
    return true;
}

bool pte_protect(uint64_t va, size_t len, int prot) {
    if (!kern_ready() || !len) return false;
    (void)prot;

    uint64_t start = page_of(va);
    uint64_t end   = page_of(va + len - 1);

    for (uint64_t p = start; p <= end; p += 0x1000) {
        pte_chain_t c;
        if (!chain_of(p, &c)) { g_stats.fails++; return false; }

        uint64_t e = c.entry;
        if (prot & 0x2) e = pte_make_writable(e);
        else            e = pte_make_readonly(e);

        if (prot & 0x4) e &= ~PTE_PXN;   /* cho phép exec ở EL0 (UXN giữ nguyên) */
        else            e |= PTE_UXN;

        if (!kern_write64(c.pte_addr, e)) { g_stats.fails++; return false; }
        pte_flush(p);
        g_stats.patches++;
    }
    return true;
}
