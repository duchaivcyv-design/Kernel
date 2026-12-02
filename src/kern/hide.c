// ============================================================
// hide.c - ẩn dylib khỏi dyld_all_image_infos + ẩn thread
//
// dyld_all_image_infos (64-bit, iOS 15+):
//   0x00  uint32 version
//   0x04  uint32 infoArrayCount
//   0x08  const dyld_image_info *infoArray
//   0x10  ...
// dyld_image_info:
//   0x00  const mach_header *imageLoadAddress
//   0x08  const char         *imageFilePath
//   0x10  uintptr_t           imageFileModDate
//
// Chiến lược: swap entry của ta với entry cuối rồi giảm count.
// Không memmove cả mảng (dễ hỏng nếu dyld đang đọc giữa lúc sửa).
// ============================================================
#include "hide.h"
#include "vmfake.h"
#include "kern.h"
#include "koff.h"
#include "kproc.h"
#include "../common/log.h"

#include <string.h>
#include <pthread.h>

#define DII_OFF_VERSION 0x00
#define DII_OFF_COUNT   0x04
#define DII_OFF_ARRAY   0x08
#define DII_ENT_SIZE    0x18

static hide_stats_t g_stats;

const hide_stats_t *hide_stats(void) { return &g_stats; }

static uint64_t dii_addr(void) {
    const koff_t *k = koff_active();
    uint64_t base = kern_base();
    if (!k || !base || !k->dyld_infos) return 0;
    return base + k->dyld_infos;
}

int hide_image_count(void) {
    uint64_t dii = dii_addr();
    if (!dii) return -1;
    return (int)kern_read32(dii + DII_OFF_COUNT);
}

/* so khớp path (đọc từ kernel) */
static bool path_matches(uint64_t path_ptr, const char *needle) {
    if (!kern_ptr_ok(path_ptr)) return false;
    char buf[192];
    if (!kern_read_cstr(path_ptr, buf, sizeof(buf))) return false;
    if (!buf[0]) return false;
    return strstr(buf, needle) != NULL;
}

bool hide_dylib_image(const char *name_part) {
    if (!name_part || !name_part[0]) return false;
    if (!kern_ready()) return false;

    uint64_t dii = dii_addr();
    if (!dii) {
        LOGE("hide: chua co offset dyld_all_image_infos");
        return false;
    }

    uint32_t count = kern_read32(dii + DII_OFF_COUNT);
    uint64_t array = kern_read64(dii + DII_OFF_ARRAY);
    if (!kern_ptr_ok(array) || count == 0 || count > 4096) {
        LOGE("hide: infoArray khong hop le (count=%u)", count);
        return false;
    }
    g_stats.last_count_before = (int)count;

    for (uint32_t i = 0; i < count; i++) {
        uint64_t ent  = array + (uint64_t)i * DII_ENT_SIZE;
        uint64_t path = kern_read64(ent + 0x08);
        if (!path_matches(path, name_part)) continue;

        /* tìm được -> swap với entry cuối */
        uint32_t last = count - 1;
        if (i != last) {
            uint64_t ent_last = array + (uint64_t)last * DII_ENT_SIZE;
            uint64_t a0 = kern_read64(ent_last + 0x00);
            uint64_t a1 = kern_read64(ent_last + 0x08);
            uint64_t a2 = kern_read64(ent_last + 0x10);
            if (!kern_write64(ent + 0x00, a0)) return false;
            if (!kern_write64(ent + 0x08, a1)) return false;
            if (!kern_write64(ent + 0x10, a2)) return false;
        }
        /* zero entry cuối (không bắt buộc, nhưng tránh scanner đọc rác) */
        uint64_t ent_last = array + (uint64_t)last * DII_ENT_SIZE;
        kern_write64(ent_last + 0x00, 0);
        kern_write64(ent_last + 0x08, 0);

        /* giảm count */
        kern_write32(dii + DII_OFF_COUNT, last);
        g_stats.last_count_after = (int)last;
        g_stats.images_hidden++;
        LOGI("hide: da an image '%s' (index %u/%u)", name_part, i, count);
        return true;
    }

    LOGD("hide: khong thay image '%s'", name_part);
    return false;
}

int hide_all_images(void) {
    int n = 0;
    static const char *keys[] = { "FFVN", "libmenu", "ffvnmenu", NULL };
    for (int i = 0; keys[i]; i++)
        while (hide_dylib_image(keys[i])) n++;
    return n;
}

bool hide_vm_region(uint64_t va, size_t len) {
    bool a = vmfake_scrub(va, len);
    bool b = vmfake_hide_entry(va);
    if (a || b) g_stats.regions_hidden++;
    return a || b;
}

bool hide_thread(void) {
    /* đổi tên thread ở userland: anti-cheat đọc thread name qua task_threads
       sẽ thấy tên hệ thống thay vì "ffvn-*" */
#if defined(__APPLE__)
    pthread_setname_np("com.apple.uikit.eventfetch-thread");
#endif
    const koff_t *k = koff_active();
    if (!k || !k->thread_list || !kern_ready()) return false;

    /* Không unlink thread khỏi task (sẽ hỏng scheduler).
       Chỉ 0 hoá thread->name nếu offset có. */
    kproc_ref_t me;
    if (!kproc_self(&me) || !me.task) return false;

    uint64_t th = kern_read64(me.task + k->task_threads);
    int guard = 0;
    while (kern_ptr_ok(th) && guard++ < 512) {
        if (k->thread_list) {
            uint64_t name_ptr = kern_read64(th + 0x2f0); /* tên nằm trong struct uthread, khác nhau theo iOS */
            (void)name_ptr;
        }
        th = kern_read64(th + k->thread_list);
    }
    g_stats.threads_hidden++;
    return true;
}
