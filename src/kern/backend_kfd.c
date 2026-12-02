// ============================================================
// backend_kfd.c - backend dùng libkfd (kfd / kfd-ios)
//
// libkfd API (các bản phổ biến):
//   int  kfd_open(void);
//   int  kfd_kread(uint64_t kaddr, void *buf, size_t len);
//   int  kfd_kwrite(uint64_t kaddr, void *buf, size_t len);
//   uint64_t kfd_kbase(void);   (một số bản không có)
//
// Vì API mỗi fork một khác, backend dò nhiều tên symbol và chấp nhận
// bản nào có đủ cặp read/write.
// ============================================================
#include "krw.h"
#include "../common/log.h"

#include <dlfcn.h>
#include <string.h>

typedef int      (*kfd_open_fn)(void);
typedef int      (*kfd_read_fn)(uint64_t, void *, size_t);
typedef int      (*kfd_write_fn)(uint64_t, void *, size_t);
typedef uint64_t (*kfd_base_fn)(void);

static void       *g_h = NULL;
static kfd_read_fn g_read = NULL;
static kfd_write_fn g_write = NULL;
static kfd_base_fn g_base = NULL;
static int         g_opened = 0;

static const char *k_paths[] = {
    "libkfd.dylib",
    "/usr/lib/libkfd.dylib",
    "/var/jb/usr/lib/libkfd.dylib",
    "/usr/local/lib/libkfd.dylib",
    "libkfd_ios.dylib",
    NULL
};

static const char *const k_open_names[]  = { "kfd_open", "kfd_init", "libkfd_open", NULL };
static const char *const k_read_names[]  = { "kfd_kread", "kfd_read", "kread_kfd", NULL };
static const char *const k_write_names[] = { "kfd_kwrite", "kfd_write", "kwrite_kfd", NULL };
static const char *const k_base_names[]  = { "kfd_kbase", "kfd_base", "kfd_get_kbase", NULL };

static void *sym_any(void *h, const char *const *names) {
    for (int i = 0; names[i]; i++) {
        void *p = dlsym(h, names[i]);
        if (p) return p;
    }
    return NULL;
}

static bool kfd_probe(void) {
    if (g_read && g_write) return true;

    for (int i = 0; k_paths[i]; i++) {
        g_h = dlopen(k_paths[i], RTLD_LAZY | RTLD_LOCAL);
        if (g_h) { LOGI("kfd: mo duoc %s", k_paths[i]); break; }
    }
    if (!g_h) { krw_diag_set_kfd(0, 0); return false; }

    g_read  = (kfd_read_fn)  sym_any(g_h, k_read_names);
    g_write = (kfd_write_fn) sym_any(g_h, k_write_names);
    g_base  = (kfd_base_fn)  sym_any(g_h, k_base_names);
    krw_diag_set_kfd(1, (g_read && g_write) ? 1 : 0);

    if (!g_read || !g_write) {
        LOGE("kfd: thieu symbol read/write");
        dlclose(g_h); g_h = NULL;
        return false;
    }

    /* mở phiên (một số bản không cần open) */
    kfd_open_fn op = (kfd_open_fn)sym_any(g_h, k_open_names);
    if (op) {
        int r = op();
        /* 0 hoặc >0 đều coi là mở được; âm là fail */
        if (r < 0 && r != -2 /* already open */) {
            LOGE("kfd: open fail (%d)", r);
            return false;
        }
        g_opened = 1;
    }

    if (g_base) {
        uint64_t b = g_base();
        if (b) kern_set_base(b);
    }
    return true;
}

static bool kfd_read(uint64_t kaddr, void *buf, size_t len) {
    if (!g_read) return false;
    int r = g_read(kaddr, buf, len);
    return r == 0 || (int)len == r;   /* một số bản trả số byte đã đọc */
}

static bool kfd_write(uint64_t kaddr, const void *buf, size_t len) {
    if (!g_write) return false;
    int r = g_write(kaddr, (void *)buf, len);
    return r == 0 || (int)len == r;
}

static void kfd_fini(void) {
    g_read = NULL; g_write = NULL; g_base = NULL;
    if (g_h) { dlclose(g_h); g_h = NULL; }
}

const kern_ops_t krw_backend_kfd = {
    .name  = "kfd",
    .prio  = 90,
    .id    = KB_KFD,
    .probe = kfd_probe,
    .read  = kfd_read,
    .write = kfd_write,
    .fini  = kfd_fini,
};
