// ============================================================
// anti_thread.c - che thread của menu
//
// Anti-cheat đọc thread list và thấy:
//   - thread tên "ffvn-aim", "ffvn-esp" -> dấu hiệu rõ ràng
//   - thread ưu tiên cao bất thường (policy khác)
//   - pthread name qua pthread_getname_np()
//
// Ở đây:
//   1. Đổi tên thread do menu tạo thành tên giống thread hệ thống
//      ("com.apple.uikit.eventfetch-thread", "com.apple.CoreMotion"...)
//   2. Hook pthread_getname_np: nếu tên chứa "ffvn"/"menu" -> trả tên giả
//   3. Hook pthread_setname_np: chặn đặt tên lộ (chỉ cho tên trong whitelist)
//   4. anti_thread_settle(): gọi sau khi tạo thread, set QoS thấp hơn để
//      không bị soi "thread ưu tiên cao bất thường"
// ============================================================
#include "anti.h"
#include "hook.h"
#include "../common/log.h"

#include <string.h>
#include <stdlib.h>

#if defined(__APPLE__)
#include <pthread.h>
#include <pthread/qos.h>

static const char *kFakeNames[] = {
    "com.apple.uikit.eventfetch-thread",
    "com.apple.CoreMotion.MotionThread",
    "com.apple.NSURLConnectionLoader",
    "com.apple.CFNetwork.CustomProtocols",
};
#define FAKE_N (int)(sizeof(kFakeNames) / sizeof(kFakeNames[0]))

/* đếm round-robin để mỗi thread một tên khác nhau */
static int g_name_idx = 0;

static const char *next_fake_name(void) {
    const char *n = kFakeNames[g_name_idx % FAKE_N];
    g_name_idx++;
    return n;
}

static bool looks_suspicious(const char *n) {
    if (!n) return false;
    if (strstr(n, "ffvn")) return true;
    if (strstr(n, "FFVN")) return true;
    if (strstr(n, "menu")) return true;
    if (strstr(n, "aim"))  return true;
    if (strstr(n, "esp"))  return true;
    return false;
}

/* ---- pthread_getname_np ---- */
typedef int (*getname_fn)(pthread_t, char *, size_t);
static getname_fn o_getname = NULL;

static int my_getname(pthread_t t, char *buf, size_t len) {
    int r = o_getname ? o_getname(t, buf, len) : -1;
    if (r == 0 && looks_suspicious(buf)) {
        const char *f = kFakeNames[0];
        strncpy(buf, f, len - 1);
        buf[len - 1] = 0;
    }
    return r;
}

/* ---- pthread_setname_np ---- */
typedef int (*setname_fn)(const char *);
static setname_fn o_setname = NULL;

static int my_setname(const char *name) {
    if (looks_suspicious(name)) {
        /* thay bằng tên giả thay vì từ chối (caller không thấy lỗi) */
        return o_setname ? o_setname(next_fake_name()) : 0;
    }
    return o_setname ? o_setname(name) : 0;
}

/* ---- pthread_create: đặt tên + QoS sau khi tạo ---- */
typedef int (*create_fn)(pthread_t *, const pthread_attr_t *, void *(*)(void *), void *);
static create_fn o_create = NULL;

static void *wrap_entry(void *arg) {
    /* arg là struct {fn, ctx} do wrapper cấp */
    void **box = (void **)arg;
    void *(*fn)(void *) = (void *(*)(void *))box[0];
    void *ctx = box[1];
    free(box);
    if (o_setname) o_setname(next_fake_name());
    return fn(ctx);
}

static int my_create(pthread_t *t, const pthread_attr_t *attr,
                     void *(*fn)(void *), void *arg) {
    if (!o_create) return -1;
    void **box = (void **)malloc(2 * sizeof(void *));
    if (!box) return o_create(t, attr, fn, arg);
    box[0] = (void *)fn;
    box[1] = arg;
    return o_create(t, attr, wrap_entry, box);
}

bool anti_thread_install(void) {
    bool any = false;
    any |= hook_symbol("pthread_getname_np", (void *)my_getname, (void **)&o_getname);
    any |= hook_symbol("pthread_setname_np", (void *)my_setname, (void **)&o_setname);
    /* KHÔNG hook pthread_create mặc định: dễ hỏng nếu game tự tạo thread
       trong lúc ta đang hook. Chỉ bật khi stealth = PARANOID. */
    if (anti_level() >= 3)
        any |= hook_symbol("pthread_create", (void *)my_create, (void **)&o_create);

    LOGD("anti_thread: %s", any ? "ok" : "fail");
    return any;
}

void anti_thread_settle(void) {
    /* QoS thấp: thread phụ không cần ưu tiên cao, tránh bị soi */
    pthread_set_qos_class_self_np(QOS_CLASS_UTILITY, 0);
}

#else

bool anti_thread_install(void) { return false; }
void anti_thread_settle(void) { }

#endif
