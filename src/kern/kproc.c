// ============================================================
// kproc.c - quét & sửa struct proc
//
// Tất cả đọc ghi đều qua kern_read/kern_write (backend đã chọn).
// Không có kernel => mọi hàm trả false, không crash.
// ============================================================
#include "kproc.h"
#include "kern.h"
#include "koff.h"
#include "../common/log.h"

#include <string.h>
#include <unistd.h>

#define SCAN_LEN     0x3000000ull   /* 48MB vùng data kernelcache */
#define SCAN_STEP    8ull
#define PROC_MAX_HITS 32

static kproc_ref_t g_self;
static bool        g_self_ok = false;
static int         g_hits = 0;

/* ---------- tiện ích ---------- */

static uint32_t field32(uint64_t base, uint32_t off) {
    if (!base || !off) return 0;
    return kern_read32(base + off);
}

static uint64_t field64(uint64_t base, uint32_t off) {
    if (!base || !off) return 0;
    return kern_read64(base + off);
}

/* p_comm là char[17]; đọc 16 byte là đủ để so */
static bool comm_looks_like(uint64_t proc, const char *want) {
    const koff_t *k = koff_active();
    if (!k || !k->proc_name) return true;      /* thiếu offset -> bỏ qua kiểm tra */
    char buf[24];
    memset(buf, 0, sizeof(buf));
    if (!kern_read(proc + k->proc_name, buf, 16)) return false;
    buf[16] = 0;
    if (!buf[0]) return false;
    return strstr(buf, want) != NULL;
}

bool kproc_comm(uint64_t proc, char *out, int cap) {
    const koff_t *k = koff_active();
    if (!k || !proc || !out || cap < 2) return false;
    return kern_read_cstr(proc + k->proc_name, out, (size_t)cap);
}

int kproc_pid(uint64_t proc) {
    const koff_t *k = koff_active();
    if (!k || !proc) return -1;
    return (int)field32(proc, k->proc_pid);
}

uint64_t kproc_task(uint64_t proc) {
    const koff_t *k = koff_active();
    if (!k || !proc) return 0;
    uint64_t t = field64(proc, k->proc_task);
    return kern_ptr_ok(t) ? t : 0;
}

uint64_t kproc_vm_map(uint64_t proc) {
    uint64_t t = kproc_task(proc);
    const koff_t *k = koff_active();
    if (!t || !k) return 0;
    uint64_t m = field64(t, k->task_vm_map);
    return kern_ptr_ok(m) ? m : 0;
}

uint64_t kproc_ucred(uint64_t proc) {
    const koff_t *k = koff_active();
    if (!k || !proc) return 0;
    uint64_t u = field64(proc, k->proc_ucred);
    return kern_ptr_ok(u) ? u : 0;
}

/* ---------- tìm proc ---------- */

uint64_t kproc_find_pid(int pid) {
    const koff_t *k = koff_active();
    uint64_t base = kern_base();
    if (!k || !base || pid <= 0) return 0;

    int hits = 0;
    uint64_t found = 0;

    for (uint64_t off = 0; off < SCAN_LEN; off += SCAN_STEP) {
        uint64_t p = base + off;
        uint32_t v = 0;
        if (!kern_read(p + k->proc_pid, &v, sizeof(v))) continue;
        if ((int)v != pid) continue;

        /* ứng viên: pid khớp -> kiểm tra task + comm */
        uint64_t t = kern_read64(p + k->proc_task);
        if (!kern_ptr_ok(t)) continue;

        /* task->proc phải trỏ ngược lại chính nó (khép vòng) */
        uint64_t back = kern_read64(t + k->task_proc);
        if (back != p) continue;

        if (!comm_looks_like(p, "FreeFire")) continue;

        hits++;
        if (!found) found = p;
        if (hits >= PROC_MAX_HITS) break;
    }

    g_hits = hits;
    if (found) LOGI("kproc: tim thay proc pid=%d tai %#llx (%d hit)", pid, found, hits);
    else       LOGE("kproc: khong tim thay proc pid=%d", pid);
    return found;
}

int kproc_scan_hits(void) { return g_hits; }

bool kproc_self(kproc_ref_t *out) {
    if (g_self_ok) { if (out) *out = g_self; return true; }

    const koff_t *k = koff_active();
    if (!k || !kern_ready()) return false;

    uint64_t p = kproc_find_pid(getpid());
    if (!p) return false;

    memset(&g_self, 0, sizeof(g_self));
    g_self.proc   = p;
    g_self.pid    = getpid();
    g_self.task   = kproc_task(p);
    g_self.vm_map = kproc_vm_map(p);
    g_self.ucred  = kproc_ucred(p);
    g_self.csflags = kproc_csflags(p);

    if (!g_self.task) {
        LOGE("kproc: co proc nhung task = 0 -> offset task sai");
        return false;
    }
    g_self_ok = true;
    if (out) *out = g_self;
    return true;
}

void kproc_forget(void) {
    memset(&g_self, 0, sizeof(g_self));
    g_self_ok = false;
}

/* ---------- csflags ---------- */

uint32_t kproc_csflags(uint64_t proc) {
    const koff_t *k = koff_active();
    if (!k || !proc || !k->proc_csflags) return 0;
    return field32(proc, k->proc_csflags);
}

bool kproc_set_csflags(uint64_t proc, uint32_t flags) {
    const koff_t *k = koff_active();
    if (!k || !proc || !k->proc_csflags) return false;
    /* đọc lại trước khi ghi để giữ các bit lạ (bản iOS mới có bit riêng) */
    uint32_t cur = field32(proc, k->proc_csflags);
    if (cur == flags) return true;
    bool ok = kern_write32(proc + k->proc_csflags, flags);
    if (ok) {
        uint32_t chk = field32(proc, k->proc_csflags);
        ok = (chk == flags);
    }
    return ok;
}

bool kproc_or_csflags(uint64_t proc, uint32_t bits) {
    return kproc_set_csflags(proc, kproc_csflags(proc) | bits);
}

bool kproc_clear_csflags(uint64_t proc, uint32_t bits) {
    return kproc_set_csflags(proc, kproc_csflags(proc) & ~bits);
}

/* ---------- unlink allproc ---------- */

bool kproc_unlink(uint64_t proc) {
    const koff_t *k = koff_active();
    if (!k || !proc || !k->proc_list) return false;

    uint64_t next = kern_read64(proc + k->proc_list);
    uint64_t prevp = kern_read64(proc + k->proc_list + 8);  /* le_prev: con trỏ tới le_next của phần tử trước */
    if (!kern_ptr_ok(next) || !kern_ptr_ok(prevp)) {
        LOGE("kproc: unlink: con tro list khong hop le");
        return false;
    }

    /* prev->le_next = next */
    if (!kern_write64(prevp, next)) return false;
    /* next->le_prev = prevp */
    if (!kern_write64(next + 8, prevp)) return false;

    LOGI("kproc: da unlink proc %#llx khoi allproc", proc);
    return true;
}

bool kproc_relink(uint64_t proc) {
    const koff_t *k = koff_active();
    if (!k || !proc || !k->proc_list) return false;
    uint64_t next = kern_read64(proc + k->proc_list);
    uint64_t prevp = kern_read64(proc + k->proc_list + 8);
    if (!kern_ptr_ok(next) || !kern_ptr_ok(prevp)) return false;
    /* khôi phục: next->le_prev = &proc->le_next, *prevp = proc */
    if (!kern_write64(next + 8, proc + k->proc_list)) return false;
    if (!kern_write64(prevp, proc)) return false;
    return true;
}

/* ---------- verify ---------- */

bool kproc_verify_offsets(void) {
    const koff_t *k = koff_active();
    if (!k) { koff_mark_verified(false, "chua nap bang"); return false; }

    uint64_t p = kproc_find_pid(getpid());
    if (!p) { koff_mark_verified(false, "khong tim thay proc"); return false; }

    uint64_t t = kern_read64(p + k->proc_task);
    if (!kern_ptr_ok(t)) { koff_mark_verified(false, "task ptr sai"); return false; }

    uint64_t back = kern_read64(t + k->task_proc);
    if (back != p) { koff_mark_verified(false, "task->proc khong khep vong"); return false; }

    uint64_t map = kern_read64(t + k->task_vm_map);
    if (!kern_ptr_ok(map)) { koff_mark_verified(false, "vm_map sai"); return false; }

    /* map->hdr.links.next phải là entry hợp lệ (start < end) */
    uint64_t hdr   = map + k->map_hdr;
    uint64_t first = kern_read64(hdr + k->map_hdr_links);
    if (kern_ptr_ok(first)) {
        uint64_t s = kern_read64(first + k->vme_start);
        uint64_t e = kern_read64(first + k->vme_end);
        if (s && e && s >= e) { koff_mark_verified(false, "vme start/end sai"); return false; }
    }

    koff_mark_verified(true, "ok");
    return true;
}
