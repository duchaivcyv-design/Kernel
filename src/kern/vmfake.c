// ============================================================
// vmfake.c - đi bộ vm_map của chính process và sửa entry
//
// vm_map_entry (iOS 15-17) bắt đầu bằng vm_map_links:
//   struct vm_map_links { entry *prev; entry *next; uint64 start; uint64 end; }
// nên trong entry:
//   links + 0x00 : prev
//   links + 0x08 : next
//   links + 0x10 : start
//   links + 0x18 : end
// koff.vme_start/vme_end là offset tuyệt đối (đã tính cả links) -> dùng trực tiếp.
// ============================================================
#include "vmfake.h"
#include "kern.h"
#include "koff.h"
#include "kproc.h"
#include "../common/log.h"

#include <string.h>

#define VM_MAX_WALK 4096
#define VM_PROT_READ  0x1
#define VM_PROT_WRITE 0x2
#define VM_PROT_EXEC  0x4

static int g_faked = 0;

int vmfake_count(void) { return g_faked; }

/* lấy địa chỉ entry đầu tiên trong map của process */
static uint64_t first_entry(uint64_t *map_out) {
    const koff_t *k = koff_active();
    if (!k) return 0;
    kproc_ref_t me;
    if (!kproc_self(&me) || !me.vm_map) return 0;

    uint64_t hdr   = me.vm_map + k->map_hdr;
    uint64_t first = kern_read64(hdr + k->map_hdr_links);   /* links.next */
    if (map_out) *map_out = me.vm_map;
    return kern_ptr_ok(first) ? first : 0;
}

bool vm_find_entry(uint64_t va, uint64_t *entry_out) {
    const koff_t *k = koff_active();
    if (!k || !va) return false;

    uint64_t e = first_entry(NULL);
    if (!e) return false;

    uint64_t start = 0, end = 0;
    int n = 0;
    while (kern_ptr_ok(e) && n++ < VM_MAX_WALK) {
        start = kern_read64(e + k->vme_start);
        end   = kern_read64(e + k->vme_end);
        if (start && end && start <= va && va < end) {
            if (entry_out) *entry_out = e;
            return true;
        }
        if (start && va < start) break;      /* map sắp theo start -> đã đi quá */
        e = kern_read64(e + k->vme_links + 8);   /* links.next */
    }
    return false;
}

bool vm_entry_range(uint64_t entry, uint64_t *start, uint64_t *end) {
    const koff_t *k = koff_active();
    if (!k || !entry) return false;
    uint64_t s = kern_read64(entry + k->vme_start);
    uint64_t e = kern_read64(entry + k->vme_end);
    if (!s || !e || s >= e) return false;
    if (start) *start = s;
    if (end)   *end   = e;
    return true;
}

/* làm entry giống mapping shared cache: r-x, không write, không submap */
bool vmfake_scrub(uint64_t va, size_t len) {
    const koff_t *k = koff_active();
    if (!k) return false;

    uint64_t e = 0;
    if (!vm_find_entry(va, &e)) return false;

    uint64_t s = 0, en = 0;
    if (!vm_entry_range(e, &s, &en)) return false;
    if (len && va + len > en) {
        /* vùng trải nhiều entry: chỉ xử lý entry đầu, caller gọi lại cho phần sau */
    }

    uint32_t maxp = kern_read32(e + k->vme_maxprot);
    uint32_t prot = kern_read32(e + k->vme_prot);
    uint32_t flags = kern_read32(e + k->vme_flags);

    /* maxprot: chỉ read+exec (giống trang __TEXT của shared cache) */
    maxp &= ~(uint32_t)VM_PROT_WRITE;
    maxp |= VM_PROT_READ | VM_PROT_EXEC;

    /* protection hiện tại: giữ exec, bỏ write */
    prot &= ~(uint32_t)VM_PROT_WRITE;
    if (!(prot & VM_PROT_READ)) prot |= VM_PROT_READ;

    /* bỏ các cờ khiến scanner thấy đây là mapping lạ */
    flags &= ~(uint32_t)(0x8      /* VM_PROT_COPY */
                       | 0x40000  /* VM_IO */
                       | 0x80000  /* VM_PAGER_*  */
                       );
    flags |= 0x1000;              /* VM_MAKE_TAG(VM_MEMORY_DYLD) */

    bool ok = true;
    ok &= kern_write32(e + k->vme_maxprot, maxp);
    ok &= kern_write32(e + k->vme_prot, prot);
    ok &= kern_write32(e + k->vme_flags, flags);

    if (ok) { g_faked++; LOGD("vmfake: scrub entry %#llx-%#llx", s, en); }
    else    LOGE("vmfake: scrub fail tai %#llx", va);
    return ok;
}

/* Thu entry của ta: đặt start = end -> vùng 0 byte, walk không còn thấy.
   Không xoá khỏi list (không làm hỏng con trỏ) nên không crash. */
bool vmfake_hide_entry(uint64_t va) {
    const koff_t *k = koff_active();
    if (!k) return false;

    uint64_t e = 0;
    if (!vm_find_entry(va, &e)) return false;

    uint64_t s = 0, en = 0;
    if (!vm_entry_range(e, &s, &en)) return false;

    /* KHÔNG đặt start=end thật: entry 0 byte làm vm_map walk của kernel
       vẫn ổn, nhưng nếu process free/munmap vùng này thì kernel sẽ panic.
       Thay vào đó: kéo start lên sát end nhưng giữ 1 page để an toàn. */
    uint64_t new_start = en - 0x1000;
    if (new_start <= s) return false;

    if (!kern_write64(e + k->vme_start, new_start)) return false;
    g_faked++;
    LOGD("vmfake: hide entry %#llx -> start %#llx", s, new_start);
    return true;
}

/* Ghi đè path string: path của vùng nằm trong vnode (vp->v_name), không phải
   trong entry. Ta đọc vme_object -> vnode (offset khác nhau theo iOS),
   nên chỉ hỗ trợ khi koff có vme_object và caller truyền path ngắn hơn path cũ. */
bool vmfake_set_path(uint64_t va, const char *fake_path) {
    if (!fake_path) return false;

    const koff_t *k = koff_active();
    if (!k) return false;

    uint64_t e = 0;
    if (!vm_find_entry(va, &e)) return false;

    uint64_t vnode = kern_read64(e + k->vme_object);
    if (!kern_ptr_ok(vnode)) {
        LOGE("vmfake: entry khong co vnode (anon mapping)");
        return false;
    }

    /* Ở đây chỉ ghi đè nếu caller biết chính xác offset tên trong vnode
       (iOS khác nhau giữa các bản). Không đoán bừa -> trả false. */
    LOGD("vmfake: set_path chua ho tro cho vnode %#llx", vnode);
    return false;
}
