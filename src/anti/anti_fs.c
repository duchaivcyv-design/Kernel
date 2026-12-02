// ============================================================
// anti_fs.c - giả lập "máy sạch" ở mức file system
//
// Hook các hàm bị anti-cheat dùng để dò JB/inject:
//   access(), stat(), lstat(), fopen(), opendir(), readlink(), getxattr()
//
// Nếu path nằm trong danh sách cần ẩn:
//   access  -> -1, errno = ENOENT
//   stat    -> -1, errno = ENOENT
//   fopen   -> NULL
//   opendir -> NULL
//   readlink-> -1
//
// Danh sách path được thêm từ anti_jb_install() và từ kernel (nếu có).
// So khớp theo tiền tố, nên "/var/jb" ẩn cả cây con.
// ============================================================
#include "anti.h"
#include "hook.h"
#include "../common/log.h"

#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <stdbool.h>

#if defined(__APPLE__)
#include <sys/stat.h>
#include <dirent.h>
#include <sys/xattr.h>
#endif

#define HIDDEN_MAX 32
#define PATH_MAX_  256

static char g_hidden[HIDDEN_MAX][PATH_MAX_];
static int  g_hidden_n = 0;

void anti_fs_add_path(const char *path) {
    if (!path || !path[0] || g_hidden_n >= HIDDEN_MAX) return;
    for (int i = 0; i < g_hidden_n; i++)
        if (strcmp(g_hidden[i], path) == 0) return;
    strncpy(g_hidden[g_hidden_n], path, PATH_MAX_ - 1);
    g_hidden[g_hidden_n][PATH_MAX_ - 1] = 0;
    g_hidden_n++;
}

bool anti_fs_path_hidden(const char *path) {
    if (!path || g_hidden_n == 0) return false;
    for (int i = 0; i < g_hidden_n; i++) {
        size_t n = strlen(g_hidden[i]);
        if (strncmp(path, g_hidden[i], n) == 0) return true;
    }
    return false;
}

#if defined(__APPLE__)
/* ---------------- hook impl ---------------- */

typedef int  (*access_fn)(const char *, int);
typedef int  (*stat_fn)(const char *, struct stat *);
typedef FILE *(*fopen_fn)(const char *, const char *);
typedef DIR *(*opendir_fn)(const char *);
typedef ssize_t (*readlink_fn)(const char *, char *, size_t);

static access_fn   o_access = NULL;
static stat_fn     o_stat   = NULL;
static stat_fn     o_lstat  = NULL;
static fopen_fn    o_fopen  = NULL;
static opendir_fn  o_opendir = NULL;
static readlink_fn o_readlink = NULL;

static int my_access(const char *p, int mode) {
    if (anti_fs_path_hidden(p)) { errno = ENOENT; return -1; }
    return o_access ? o_access(p, mode) : -1;
}

static int my_stat(const char *p, struct stat *st) {
    if (anti_fs_path_hidden(p)) { errno = ENOENT; return -1; }
    return o_stat ? o_stat(p, st) : -1;
}

static int my_lstat(const char *p, struct stat *st) {
    if (anti_fs_path_hidden(p)) { errno = ENOENT; return -1; }
    return o_lstat ? o_lstat(p, st) : -1;
}

static FILE *my_fopen(const char *p, const char *m) {
    if (anti_fs_path_hidden(p)) { errno = ENOENT; return NULL; }
    return o_fopen ? o_fopen(p, m) : NULL;
}

static DIR *my_opendir(const char *p) {
    if (anti_fs_path_hidden(p)) { errno = ENOENT; return NULL; }
    return o_opendir ? o_opendir(p) : NULL;
}

static ssize_t my_readlink(const char *p, char *buf, size_t n) {
    if (anti_fs_path_hidden(p)) { errno = ENOENT; return -1; }
    return o_readlink ? o_readlink(p, buf, n) : -1;
}

bool anti_fs_install(void) {
    bool any = false;
    any |= hook_symbol("access",   (void *)my_access,   (void **)&o_access);
    any |= hook_symbol("stat",     (void *)my_stat,     (void **)&o_stat);
    any |= hook_symbol("lstat",    (void *)my_lstat,    (void **)&o_lstat);
    any |= hook_symbol("fopen",    (void *)my_fopen,    (void **)&o_fopen);
    any |= hook_symbol("opendir",  (void *)my_opendir,  (void **)&o_opendir);
    any |= hook_symbol("readlink", (void *)my_readlink, (void **)&o_readlink);
    LOGD("anti_fs: %s (%d path)", any ? "ok" : "fail", g_hidden_n);
    return any;
}

#else   /* bản dev trên Linux */

bool anti_fs_install(void) { return false; }

#endif
