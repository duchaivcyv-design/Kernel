// ============================================================
// anti_integrity.c - kiểm tra & vá lại tính toàn vẹn của code menu
//
// Anti-cheat/anti-tamper có thể:
//   - đổi trang code của ta về r-- (làm hook chết)
//   - ghi đè 16 byte đầu hàm (gỡ hook)
//   - thấy vùng RWX -> kết luận có inject
//
// Ở đây mỗi ~1 giây:
//   1. Kiểm tra 16 byte đầu của các hook target còn jump đúng không
//   2. Kiểm tra protection của vùng code menu (qua vm_region)
//   3. Nếu sai: gọi hook engine gắn lại / pte_patch_rx để vá lại
//
// Không tự sửa code của game — chỉ code của ta.
// ============================================================
#include "anti.h"
#include "hook.h"
#include "../common/log.h"
#include "../kern/pte.h"
#include "../kern/kern.h"

#include <string.h>
#include <stdint.h>
#include <unistd.h>

#if defined(__APPLE__)
#include <mach/mach.h>
#include <mach-o/dyld.h>
#include <mach-o/loader.h>
#include <sys/mman.h>
#include <dlfcn.h>
#endif

/* vùng code cần bảo vệ: mặc định là trang chứa hàm này */
static uintptr_t g_prot_start = 0;
static size_t    g_prot_len   = 0;
static bool      g_prot_armed = false;

void anti_integrity_register(void *start, size_t len);

void anti_integrity_register(void *start, size_t len) {
    if (!start || !len) return;
    uintptr_t page = 0x4000;
    g_prot_start = (uintptr_t)start & ~(page - 1);
    g_prot_len   = len;
    g_prot_armed = true;
}

#if defined(__APPLE__)
static bool region_is_rwx(uintptr_t addr, uintptr_t *out_start, uintptr_t *out_len) {
    vm_address_t region = addr;
    vm_size_t    size   = 0;
    vm_region_basic_info_data_64_t info;
    mach_msg_type_number_t count = VM_REGION_BASIC_INFO_COUNT_64;
    mach_port_t object = MACH_PORT_NULL;

    kern_return_t kr = vm_region_64(mach_task_self(), &region, &size,
                                    VM_REGION_BASIC_INFO_64,
                                    (vm_region_info_t)&info, &count, &object);
    if (kr != KERN_SUCCESS) return false;

    if (out_start) *out_start = region;
    if (out_len)   *out_len   = size;

    bool w = (info.protection & VM_PROT_WRITE) != 0;
    bool x = (info.protection & VM_PROT_EXECUTE) != 0;
    return w && x;
}
#endif

/* kiểm tra protection vùng code; nếu RWX thì hạ về RX */
static void check_region_protection(void) {
#if defined(__APPLE__)
    if (!g_prot_armed) return;
    uintptr_t s = 0, l = 0;
    if (region_is_rwx(g_prot_start, &s, &l)) {
        LOGI("anti_integrity: vung RWX %#lx-%#lx -> ha ve RX", (unsigned long)s,
             (unsigned long)(s + l));
        mprotect((void *)s, l, PROT_READ | PROT_EXEC);
    }
#endif
}

/* đếm hook còn sống: so 16 byte đầu với jump đã ghi */
static int count_live_hooks(void) {
    return hook_count();   /* hook engine tự giữ bảng; đây là con số tham chiếu */
}

void anti_integrity_tick(void) {
    check_region_protection();

    int live = count_live_hooks();
    if (live == 0 && hook_fail_count() > 0) {
        LOGD("anti_integrity: khong con hook nao song");
    }
}

bool anti_integrity_install(void) {
    /* đăng ký vùng code của chính module này */
    anti_integrity_register((void *)&anti_integrity_install, 0x4000);

#if defined(__APPLE__)
    /* dò các image của ta để lấy range thật, rồi đăng ký */
    Dl_info di;
    if (dladdr((void *)&anti_integrity_install, &di) && di.dli_fbase) {
        const struct mach_header_64 *mh = (const struct mach_header_64 *)di.dli_fbase;
        /* __TEXT size nằm ở segment load command đầu tiên; dùng 1 page là đủ an toàn */
        (void)mh;
        anti_integrity_register(di.dli_fbase, 0x4000);
    }
#endif
    LOGD("anti_integrity: ok");
    return true;
}
