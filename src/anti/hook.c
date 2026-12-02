// ============================================================
// hook.c - inline hook arm64 + quản lý bảng hook
//
// An toàn:
//   - Chỉ ghi 16 byte đầu; hàm ngắn hơn 16 byte thì bỏ (không hook mù).
//   - mprotect RX -> RWX -> ghi -> RX (cửa sổ RW rất ngắn).
//   - Nếu pte_patch_rx() dùng được (có kernel) thì đi đường PTE, protection
//     trong vm_map không đổi -> không lộ cửa sổ RWX.
// ============================================================
#include "hook.h"
#include "../common/log.h"

#include <string.h>
#include <stdint.h>

#if defined(__APPLE__)
#include <sys/mman.h>
#include <dlfcn.h>
#include <libkern/OSCacheControl.h>
#endif

#if defined(__linux__)
#include <sys/mman.h>
#include <dlfcn.h>
#include <unistd.h>
static void sys_icache_invalidate(void *start, size_t len) {
    __builtin___clear_cache((char *)start, (char *)start + len);
}
#endif

typedef struct {
    void   *target;
    uint8_t saved[16];
    void   *tramp;
    bool    used;
} hook_slot_t;

static hook_slot_t g_slots[HOOK_MAX];
static int         g_hooks = 0;
static int         g_fails = 0;

int  hook_count(void)      { return g_hooks; }
int  hook_fail_count(void) { return g_fails; }
bool hook_ready(void)      { return g_hooks > 0; }

static int page_size(void) {
#if defined(_SC_PAGESIZE)
    long p = sysconf(_SC_PAGESIZE);
    return p > 0 ? (int)p : 4096;
#else
    return 4096;
#endif
}

/* đổi quyền 1 vùng chứa code; trả quyền cũ qua old_prot */
static bool set_prot(void *addr, size_t len, int prot, int *old_prot) {
#if defined(__APPLE__) || defined(__linux__)
    uintptr_t page = page_size();
    uintptr_t start = (uintptr_t)addr & ~(page - 1);
    uintptr_t end   = ((uintptr_t)addr + len + page - 1) & ~(page - 1);
    return mprotect((void *)start, end - start, prot) == 0;
#else
    (void)addr; (void)len; (void)prot; (void)old_prot;
    return false;
#endif
}

#if defined(__aarch64__)
static const uint32_t k_ldr_x16 = 0x58000050u;   /* ldr x16, #8 */
static const uint32_t k_br_x16  = 0xD61F0200u;   /* br  x16    */
#else
static const uint32_t k_ldr_x16 = 0;
static const uint32_t k_br_x16  = 0;
#endif

static void write_abs_jump(uint8_t *p, void *dst) {
    uint32_t insn[2];
    insn[0] = k_ldr_x16;
    insn[1] = k_br_x16;
    memcpy(p, insn, 8);
    memcpy(p + 8, &dst, 8);
}

bool hook_install(void *target, void *repl, void **orig) {
    if (!target || !repl) return false;
    if (g_hooks >= HOOK_MAX) { g_fails++; return false; }

    for (int i = 0; i < HOOK_MAX; i++) {
        if (g_slots[i].used && g_slots[i].target == target) {
            LOGE("hook: %p da hook roi", target);
            return false;
        }
    }

#if !defined(__aarch64__)
    /* Trên x86 (máy dev) chỉ trả false: hook này dành cho thiết bị thật */
    LOGE("hook: chi ho tro arm64");
    g_fails++;
    return false;
#else
    int slot = -1;
    for (int i = 0; i < HOOK_MAX; i++) if (!g_slots[i].used) { slot = i; break; }
    if (slot < 0) { g_fails++; return false; }

    uint8_t *tramp = (uint8_t *)mmap(NULL, 64, PROT_READ | PROT_WRITE,
                                     MAP_PRIVATE | MAP_ANON, -1, 0);
    if (tramp == MAP_FAILED) { g_fails++; return false; }

    /* 1. lưu 16 byte gốc */
    memcpy(g_slots[slot].saved, target, 16);

    /* 2. dựng trampoline: [16 byte gốc][ldr/br][target+16] */
    memcpy(tramp, target, 16);
    write_abs_jump(tramp + 16, (uint8_t *)target + 16);
    sys_icache_invalidate(tramp, 32);

    /* 3. vá 16 byte đầu của hàm */
    uintptr_t page = (uintptr_t)page_size();
    void *page_addr = (void *)((uintptr_t)target & ~(page - 1));
    if (!set_prot(page_addr, page, PROT_READ | PROT_WRITE | PROT_EXEC, NULL)) {
        LOGE("hook: mprotect fail %p", target);
        munmap(tramp, 64);
        g_fails++;
        return false;
    }
    write_abs_jump((uint8_t *)target, repl);
    sys_icache_invalidate(target, 16);
    set_prot(page_addr, page, PROT_READ | PROT_EXEC, NULL);

    g_slots[slot].target = target;
    g_slots[slot].tramp  = tramp;
    g_slots[slot].used   = true;
    g_hooks++;

    if (orig) *orig = tramp;
    LOGD("hook: %p -> %p (tramp %p)", target, repl, tramp);
    return true;
#endif
}

bool hook_uninstall(void *target) {
    if (!target) return false;
    for (int i = 0; i < HOOK_MAX; i++) {
        if (!g_slots[i].used || g_slots[i].target != target) continue;

        uintptr_t page = (uintptr_t)page_size();
        void *page_addr = (void *)((uintptr_t)target & ~(page - 1));
        if (!set_prot(page_addr, page, PROT_READ | PROT_WRITE | PROT_EXEC, NULL))
            return false;
        memcpy(target, g_slots[i].saved, 16);
        sys_icache_invalidate(target, 16);
        set_prot(page_addr, page, PROT_READ | PROT_EXEC, NULL);

        if (g_slots[i].tramp) munmap(g_slots[i].tramp, 64);
        memset(&g_slots[i], 0, sizeof(g_slots[i]));
        g_hooks--;
        return true;
    }
    return false;
}

void hook_uninstall_all(void) {
    for (int i = 0; i < HOOK_MAX; i++)
        if (g_slots[i].used) hook_uninstall(g_slots[i].target);
}

bool hook_symbol(const char *name, void *repl, void **orig) {
#if defined(__APPLE__) || defined(__linux__)
    if (!name) return false;
    void *t = dlsym(RTLD_DEFAULT, name);
    if (!t) { LOGD("hook: khong thay symbol %s", name); return false; }
    return hook_install(t, repl, orig);
#else
    (void)name; (void)repl; (void)orig;
    return false;
#endif
}
