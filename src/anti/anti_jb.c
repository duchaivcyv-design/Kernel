// ============================================================
// anti_jb.c - giả lập "máy chưa jailbreak"
//
// Hai việc:
//   1. Nạp danh sách path JB vào anti_fs (ẩn khỏi access/stat/fopen/...)
//   2. Hook getenv() để trả NULL cho các biến môi trường do JB/tweak đặt
//      (DYLD_INSERT_LIBRARIES, DYLD_FORCE_FLAT_NAMESPACE, _MSSafeMode...)
//
// Lưu ý: KHÔNG hook getenv cho mọi biến — chỉ các biến trong danh sách.
// ============================================================
#include "anti.h"
#include "hook.h"
#include "../common/log.h"

#include <string.h>
#include <stdlib.h>

/* Danh sách path JB phổ biến (Sileo / Zebra / Cydia / rootless / rootful) */
static const char *kJbPaths[] = {
    "/var/jb",
    "/Applications/Cydia.app",
    "/Applications/Sileo.app",
    "/Applications/Zebra.app",
    "/Library/MobileSubstrate",
    "/Library/PreferenceBundles",
    "/Library/PreferenceLoader",
    "/usr/lib/libsubstrate.dylib",
    "/usr/lib/libhooker.dylib",
    "/usr/lib/libellekit.dylib",
    "/usr/libexec/substrate",
    "/usr/libexec/substituted",
    "/usr/sbin/sshd",
    "/usr/bin/ssh",
    "/usr/bin/cycript",
    "/usr/bin/frida",
    "/etc/apt",
    "/etc/dpkg",
    "/var/lib/dpkg",
    "/var/mobile/Library/Sileo",
    "/var/mobile/Library/Preferences/com.saurik.Cydia.plist",
    "/.installed_unc0ver",
    "/.installed_taurine",
    "/.bootstrapped",
    "/private/preboot",
    "/usr/share/jailbreak",
    NULL
};

/* Biến môi trường cần giả "không tồn tại" */
static const char *kEnvHide[] = {
    "DYLD_INSERT_LIBRARIES",
    "DYLD_FORCE_FLAT_NAMESPACE",
    "DYLD_LIBRARY_PATH",
    "_MSSafeMode",
    "_MSHookMessageEx",
    "JAILBREAK",
    "JB_ROOT",
    "SUBSTRATE_ROOT",
    NULL
};

#if defined(__APPLE__)
typedef char *(*getenv_fn)(const char *);
static getenv_fn orig_getenv = NULL;

static char *my_getenv(const char *name) {
    if (name) {
        for (int i = 0; kEnvHide[i]; i++)
            if (strcmp(name, kEnvHide[i]) == 0) return NULL;
        /* frida đặt FRIDA_* */
        if (strncmp(name, "FRIDA", 5) == 0) return NULL;
    }
    return orig_getenv ? orig_getenv(name) : NULL;
}
#endif

/* Đếm path JB thật sự tồn tại (chỉ dùng cho chẩn đoán, không dùng để quyết định) */
static int count_real_jb_paths(void) {
    /* Không dùng access() ở đây vì đã bị hook -> luôn ENOENT.
       Dùng syscall trực tiếp qua open() bản gốc nếu cần; ở đây trả -1. */
    return -1;
}

bool anti_jb_install(void) {
    int added = 0;
    for (int i = 0; kJbPaths[i]; i++) {
        anti_fs_add_path(kJbPaths[i]);
        added++;
    }

#if defined(__APPLE__)
    bool ok = hook_symbol("getenv", (void *)my_getenv, (void **)&orig_getenv);
#else
    bool ok = false;
#endif

    LOGD("anti_jb: %d path, getenv=%s (jb that: %d)",
         added, ok ? "ok" : "no", count_real_jb_paths());
    return added > 0;
}
