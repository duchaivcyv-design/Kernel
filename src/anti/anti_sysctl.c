// ============================================================
// anti_sysctl.c - che process khỏi sysctl(KERN_PROC_*) và proc_listallpids
//
// Anti-cheat hay dùng:
//   sysctl({CTL_KERN, KERN_PROC, KERN_PROC_ALL}, ...)      -> thấy process lạ
//   sysctl({CTL_KERN, KERN_PROC, KERN_PROC_PID, mypid})    -> đọc thông tin ta
//   proc_listallpids()                                     -> như trên
//   proc_pidinfo()                                          -> đường dẫn binary
//
// Ở đây:
//   - Filter KERN_PROC_ALL: bỏ entry của chính pid ta ra khỏi kết quả.
//   - KERN_PROC_PID == pid ta: trả ENOENT.
//   - proc_listallpids: gọi bản gốc rồi nén mảng bỏ pid ta.
//   - proc_pidinfo: trả 0 cho pid ta.
// ============================================================
#include "anti.h"
#include "hook.h"
#include "../common/log.h"

#include <string.h>
#include <errno.h>
#include <unistd.h>

#if defined(__APPLE__)
#include <sys/sysctl.h>
#include <sys/types.h>
#endif

/* ---------------- sysctl ---------------- */
#if defined(__APPLE__)
typedef int (*sysctl_fn)(int *, u_int, void *, size_t *, void *, size_t);
static sysctl_fn orig_sysctl = NULL;

#define CTL_KERN_           1
#define KERN_PROC_          14
#define KERN_PROC_ALL_      0
#define KERN_PROC_PID_      1
#define KERN_PROC_PGRP_     2
#define KERN_PROC_SESSION_  3
#define KERN_PROC_TTY_      4
#define KERN_PROC_UID_      5
#define KERN_PROC_RUID_     6

/* struct kinfo_proc: kp_proc.p_pid nằm ở 0x10 (arm64, iOS) */
#define KINFO_PID_OFF 0x10
#define KINFO_SIZE    0x280

static int my_sysctl(int *name, u_int namelen, void *oldp, size_t *oldlenp,
                     void *newp, size_t newlen) {
    if (!orig_sysctl) return -1;

    if (name && namelen >= 4 && name[0] == CTL_KERN_ && name[1] == KERN_PROC_) {
        int kind = name[2];
        int pid  = (int)getpid();

        /* hỏi thẳng process ta -> không tồn tại */
        if (kind == KERN_PROC_PID_ && name[3] == pid) {
            if (oldlenp) *oldlenp = 0;
            return 0;
        }

        int r = orig_sysctl(name, namelen, oldp, oldlenp, newp, newlen);

        /* lọc bỏ entry của ta khỏi danh sách */
        if (r == 0 && oldp && oldlenp && kind != KERN_PROC_PID_ &&
            *oldlenp >= KINFO_SIZE) {
            uint8_t *p = (uint8_t *)oldp;
            size_t n = *oldlenp / KINFO_SIZE;
            size_t out = 0;
            for (size_t i = 0; i < n; i++) {
                uint8_t *e = p + i * KINFO_SIZE;
                int epid = 0;
                memcpy(&epid, e + KINFO_PID_OFF, sizeof(epid));
                if (epid == pid) continue;       /* bỏ ta */
                if (out != i) memmove(p + out * KINFO_SIZE, e, KINFO_SIZE);
                out++;
            }
            *oldlenp = out * KINFO_SIZE;
        }
        return r;
    }

    return orig_sysctl(name, namelen, oldp, oldlenp, newp, newlen);
}

/* ---------------- proc_listallpids ---------------- */
typedef int (*plap_fn)(void *, int);
static plap_fn orig_plap = NULL;

static int my_proc_listallpids(void *buf, int bufsize) {
    if (!orig_plap) return 0;
    int n = orig_plap(buf, bufsize);
    if (n <= 0 || !buf) return n;

    int *pids = (int *)buf;
    int pid = (int)getpid();
    int out = 0;
    for (int i = 0; i < n; i++) {
        if (pids[i] == pid) continue;
        pids[out++] = pids[i];
    }
    return out;
}

/* ---------------- proc_pidinfo ---------------- */
typedef int (*ppi_fn)(int, int, uint64_t, void *, int);
static ppi_fn orig_ppi = NULL;

static int my_proc_pidinfo(int pid, int flavor, uint64_t arg, void *buffer, int size) {
    if (pid == (int)getpid()) { errno = ESRCH; return 0; }
    if (!orig_ppi) return 0;
    return orig_ppi(pid, flavor, arg, buffer, size);
}

/* ---------------- install ---------------- */
bool anti_sysctl_install(void) {
    bool any = false;
    any |= hook_symbol("sysctl",   (void *)my_sysctl,          (void **)&orig_sysctl);
    any |= hook_symbol("proc_listallpids", (void *)my_proc_listallpids, (void **)&orig_plap);
    any |= hook_symbol("proc_pidinfo",     (void *)my_proc_pidinfo,     (void **)&orig_ppi);
    LOGD("anti_sysctl: %s", any ? "ok" : "fail");
    return any;
}

#else  /* !__APPLE__: bản dev trên Linux, không hook */

bool anti_sysctl_install(void) { return false; }

#endif
