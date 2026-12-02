// ============================================================
// krw.c - đăng ký backend + fallback userland
//
// Backend "user" luôn probe OK, prio thấp nhất -> nếu không có kernel
// thì kern_init() vẫn trả về một backend hợp lệ, mọi kern_read/write fail
// nhưng menu + hook userland vẫn chạy.
// ============================================================
#include "krw.h"
#include "../common/log.h"

#include <string.h>

static krw_diag_t g_diag;

/* ---------- backend userland ---------- */
static bool user_probe(void) { return true; }
static bool user_read(uint64_t a, void *b, size_t n)  { (void)a; (void)b; (void)n; return false; }
static bool user_write(uint64_t a, const void *b, size_t n) { (void)a; (void)b; (void)n; return false; }

const kern_ops_t krw_backend_user = {
    .name  = "user",
    .prio  = 0,
    .id    = KB_USER,
    .probe = user_probe,
    .read  = user_read,
    .write = user_write,
    .fini  = NULL,
};

/* Backend tự set g_diag qua hàm này (backend_*.c gọi) */
void krw_diag_set_libkrw(int found, int sym) { g_diag.libkrw_found = found; g_diag.libkrw_sym = sym; }
void krw_diag_set_kfd(int found, int sym)    { g_diag.kfd_found = found; g_diag.kfd_sym = sym; }

const krw_diag_t *krw_diag(void) { return &g_diag; }

void krw_register_all(void) {
    static int done = 0;
    if (done) return;
    done = 1;
    memset(&g_diag, 0, sizeof(g_diag));
    kern_register(&krw_backend_libkrw);
    kern_register(&krw_backend_kfd);
    kern_register(&krw_backend_user);
    g_diag.user_active = 1;
    LOGI("krw: da dang ky %d backend", kern_backend_count());
}

/* constructor: chạy trước main/tweak init, không cần gọi tay */
__attribute__((constructor))
static void krw_ctor(void) { krw_register_all(); }
