// ============================================================
// backend_libkrw.c - backend dùng libkrw (chuẩn của các JB hiện nay)
//
// libkrw API:
//   int      kread(uint64_t kaddr, void *buf, size_t len);
//   int      kwrite(uint64_t kaddr, void *buf, size_t len);
//   uint64_t kbase(void);          // có bản đặt tên là kernel_base
//
// Không link cứng: dlopen + dlsym, thiếu symbol thì probe fail.
// ============================================================
#include "krw.h"
#include "../common/log.h"

#include <dlfcn.h>
#include <string.h>

typedef int      (*kread_fn)(uint64_t, void *, size_t);
typedef int      (*kwrite_fn)(uint64_t, void *, size_t);
typedef uint64_t (*kbase_fn)(void);

static void        *g_h = NULL;
static kread_fn     g_kread = NULL;
static kwrite_fn    g_kwrite = NULL;
static kbase_fn     g_kbase = NULL;

/* libkrw có thể nằm ở nhiều chỗ tuỳ JB */
static const char *k_paths[] = {
    "libkrw.dylib",
    "/usr/lib/libkrw.dylib",
    "/usr/local/lib/libkrw.dylib",
    "/var/jb/usr/lib/libkrw.dylib",
    "libkrw0.dylib",
    NULL
};

static void *sym_any(void *h, const char *const *names) {
    for (int i = 0; names[i]; i++) {
        void *p = dlsym(h, names[i]);
        if (p) return p;
    }
    return NULL;
}

static const char *const k_kread_names[]  = { "kread", "kreadbuf", "krw_read", NULL };
static const char *const k_kwrite_names[] = { "kwrite", "kwritebuf", "krw_write", NULL };
static const char *const k_kbase_names[]  = { "kbase", "kernel_base", "get_kbase", NULL };

static bool krw_probe(void) {
    if (g_kread && g_kwrite) return true;

    for (int i = 0; k_paths[i]; i++) {
        g_h = dlopen(k_paths[i], RTLD_LAZY | RTLD_LOCAL);
        if (g_h) { LOGI("libkrw: mo duoc %s", k_paths[i]); break; }
    }
    if (!g_h) { krw_diag_set_libkrw(0, 0); return false; }

    g_kread  = (kread_fn)  sym_any(g_h, k_kread_names);
    g_kwrite = (kwrite_fn) sym_any(g_h, k_kwrite_names);
    g_kbase  = (kbase_fn)  sym_any(g_h, k_kbase_names);

    krw_diag_set_libkrw(1, (g_kread && g_kwrite) ? 1 : 0);

    if (!g_kread || !g_kwrite) {
        LOGE("libkrw: thieu symbol (kread=%p kwrite=%p)", (void *)g_kread, (void *)g_kwrite);
        dlclose(g_h);
        g_h = NULL;
        return false;
    }

    /* base: nếu libkrw không cung cấp, để kproc tự dò bằng vnode kernel */
    if (g_kbase) {
        uint64_t b = g_kbase();
        if (b) kern_set_base(b);
    }
    return true;
}

static bool krw_read(uint64_t kaddr, void *buf, size_t len) {
    if (!g_kread) return false;
    /* libkrw trả 0 = OK */
    return g_kread(kaddr, buf, len) == 0;
}

static bool krw_write(uint64_t kaddr, const void *buf, size_t len) {
    if (!g_kwrite) return false;
    /* một số bản khai báo non-const -> bỏ const bằng cast, không sửa dữ liệu */
    return g_kwrite(kaddr, (void *)buf, len) == 0;
}

static void krw_fini(void) {
    g_kread = NULL; g_kwrite = NULL; g_kbase = NULL;
    if (g_h) { dlclose(g_h); g_h = NULL; }
}

const kern_ops_t krw_backend_libkrw = {
    .name  = "libkrw",
    .prio  = 100,
    .id    = KB_LIBKRW,
    .probe = krw_probe,
    .read  = krw_read,
    .write = krw_write,
    .fini  = krw_fini,
};
