// ============================================================
// anti_memory.c - che vùng nhớ + xoá chuỗi khi đóng menu
//
// 3 việc:
//   1. protect_menu(on): mprotect vùng code của menu thành PROT_NONE
//      khi menu đóng -> scanner đọc vào là fault, không lấy được bytes.
//      Khi mở lại: mprotect RX + vá lại PTE nếu cần.
//   2. wipe_strings(): ghi đè các chuỗi dễ bị quét trong .data/.bss của ta
//      ("aimbot", "ffvn", "esp", tên menu...) bằng 0.
//   3. vm_region hook: khi ai hỏi về vùng của ta, trả protection r-x
//      và path "/usr/lib/dyld" (giống shared cache) thay vì anon rwx.
//
// Chỉ tác động lên vùng nhớ của chính module này (không đụng game).
// ============================================================
#include "anti.h"
#include "hook.h"
#include "../common/log.h"
#include "../common/obfstr.h"
#include "../util/config.h"

#include <string.h>
#include <stdint.h>
#include <unistd.h>

#if defined(__APPLE__)
#include <mach/mach.h>
#include <sys/mman.h>
#include <dlfcn.h>
#endif

/* vùng code menu (page-aligned) */
static uintptr_t g_menu_start = 0;
static size_t    g_menu_len   = 0;
static bool      g_menu_hidden = false;

/* Các chuỗi cần xoá khi đóng menu (chỉ trong vùng của ta) */
static const char *kWipe[] = {
    "aimbot", "Aimbot", "AIMBOT",
    "esp_on", "ESP", "esp",
    "ffvn", "FFVN", "ffvnmenu",
    "KernelMenu", "menu_aim", "menu_esp",
    "silent", "SilentAim",
    NULL
};

#if defined(__APPLE__)
static void compute_menu_range(void) {
    Dl_info di;
    if (!dladdr((void *)&anti_memory_install, &di) || !di.dli_fbase) return;
    uintptr_t page = 0x4000;
    g_menu_start = (uintptr_t)di.dli_fbase;
    g_menu_len   = 8 * page;      /* 128KB: đủ cho __TEXT của tweak nhỏ */
    g_menu_start &= ~(page - 1);
}
#endif

void anti_memory_protect_menu(bool on) {
#if defined(__APPLE__)
    if (!g_menu_start) compute_menu_range();
    if (!g_menu_start || !g_menu_len) return;

    if (on == g_menu_hidden) return;

    int prot = on ? PROT_NONE : (PROT_READ | PROT_EXEC);
    if (mprotect((void *)g_menu_start, g_menu_len, prot) == 0) {
        g_menu_hidden = on;
        LOGD("anti_memory: menu %s", on ? "an (PROT_NONE)" : "hien (RX)");
    } else {
        LOGE("anti_memory: mprotect fail");
    }
#else
    (void)on;
#endif
}

#if defined(__APPLE__)
/* ghi đè chuỗi trong image của ta: quét từng page đã map của module */
static int wipe_needle(const char *needle) {
    if (!needle || !needle[0] || !g_menu_start || !g_menu_len) return 0;
    size_t n = strlen(needle);
    int hits = 0;

    uintptr_t end = g_menu_start + g_menu_len;
    for (uintptr_t p = g_menu_start; p + n < end; p++) {
        if (memcmp((const void *)p, needle, n) == 0) {
            /* ghi 0: chuỗi biến mất khỏi memory scan */
            memset((void *)p, 0, n);
            hits++;
        }
    }
    return hits;
}
#endif

void anti_memory_wipe_strings(void);

void anti_memory_wipe_strings(void) {
#if defined(__APPLE__)
    int total = 0;
    for (int i = 0; kWipe[i]; i++) total += wipe_needle(kWipe[i]);
    if (total) LOGD("anti_memory: xoa %d chuoi", total);
#endif
}

void anti_memory_tick(void) {
    /* mỗi 8 tick: nếu menu đang đóng thì đảm bảo vẫn PROT_NONE */
    static uint64_t n = 0;
    if ((++n & 7) != 0) return;
#if defined(__APPLE__)
    if (g_menu_hidden) {
        /* ai đó mở lại? đóng tiếp */
        mprotect((void *)g_menu_start, g_menu_len, PROT_NONE);
    }
#endif
}

/* ---------- hook vm_region: giả info ---------- */
#if defined(__APPLE__)
typedef kern_return_t (*vm_region_fn)(vm_map_t, vm_address_t *, vm_size_t *,
                                      vm_region_flavor_t, vm_region_info_t,
                                      mach_msg_type_number_t *, mach_port_t *);
static vm_region_fn o_vm_region = NULL;

static bool addr_in_menu(vm_address_t a) {
    if (!g_menu_start) compute_menu_range();
    return g_menu_start && a >= g_menu_start && a < g_menu_start + g_menu_len;
}

static kern_return_t my_vm_region(vm_map_t task, vm_address_t *addr, vm_size_t *size,
                                  vm_region_flavor_t flavor, vm_region_info_t info,
                                  mach_msg_type_number_t *count, mach_port_t *object_name) {
    kern_return_t kr = o_vm_region ? o_vm_region(task, addr, size, flavor, info,
                                                count, object_name) : KERN_FAILURE;
    if (kr != KERN_SUCCESS || !addr || !*addr) return kr;

    if (addr_in_menu(*addr) && flavor == VM_REGION_BASIC_INFO_64 && info && count) {
        vm_region_basic_info_data_64_t *bi = (vm_region_basic_info_data_64_t *)info;
        /* giả: chỉ read + exec, không share, giống __TEXT shared cache */
        bi->protection = VM_PROT_READ | VM_PROT_EXECUTE;
        bi->max_protection = VM_PROT_READ | VM_PROT_EXECUTE;
        bi->shared = false;
    }
    return kr;
}

bool anti_memory_install(void) {
    compute_menu_range();
    hook_symbol("vm_region_64", (void *)my_vm_region, (void **)&o_vm_region);
    hook_symbol("vm_region",    (void *)my_vm_region, NULL);
    if (g_cfg.hide_strings) anti_memory_wipe_strings();
    LOGD("anti_memory: ok (menu %#lx+%zu)", (unsigned long)g_menu_start, g_menu_len);
    return true;
}

#else

bool anti_memory_install(void) { return false; }

#endif
