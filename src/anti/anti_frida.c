// ============================================================
// anti_frida.c - che dấu frida
//
// Frida để lại rất nhiều dấu:
//   - pipe tên "frida-<pid>" / "linjector"
//   - cổng 27042/27043
//   - thread tên "gum-js-loop", "gmain", "pool-frida"
//   - vùng nhớ rwx map từ "frida-agent.dylib"
//   - chuỗi "frida:rpc", "FridaScript"
//
// Ở đây xử lý 3 đường hay bị quét nhất mà không cần kernel:
//   1. strstr/strcmp: chặn so khớp với chuỗi chứa "frida" -> game tự so
//      sẽ không thấy (chỉ áp dụng khi needle chứa "frida"/"gum-js").
//   2. connect(): chặn kết nối tới unix socket /dev/socket/... hoặc TCP
//      27042/27043 (nếu anti-cheat thử dò agent).
//   3. getenv("FRIDA_*") đã xử lý trong anti_jb.
//
// Lưu ý: nếu chính bạn đang debug bằng frida thì hook này sẽ làm frida
// không kết nối được. Tắt mức stealth khi cần debug.
// ============================================================
#include "anti.h"
#include "hook.h"
#include "../common/log.h"

#include <string.h>
#include <errno.h>

#if defined(__APPLE__)
#include <sys/socket.h>
#include <sys/un.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#endif

static bool looks_frida(const char *s) {
    if (!s) return false;
    if (strstr(s, "frida")) return true;
    if (strstr(s, "Frida")) return true;
    if (strstr(s, "gum-js")) return true;
    if (strstr(s, "linjector")) return true;
    return false;
}

#if defined(__APPLE__)
/* ---- strstr ---- */
typedef char *(*strstr_fn)(const char *, const char *);
static strstr_fn o_strstr = NULL;

static char *my_strstr(const char *hay, const char *needle) {
    if (looks_frida(needle)) return NULL;
    return o_strstr ? o_strstr(hay, needle) : NULL;
}

/* ---- strcmp ---- */
typedef int (*strcmp_fn)(const char *, const char *);
static strcmp_fn o_strcmp = NULL;

static int my_strcmp(const char *a, const char *b) {
    if (looks_frida(b)) return 1;      /* luôn "khác" */
    return o_strcmp ? o_strcmp(a, b) : 1;
}

/* ---- connect ---- */
typedef int (*connect_fn)(int, const struct sockaddr *, socklen_t);
static connect_fn o_connect = NULL;

static int my_connect(int fd, const struct sockaddr *addr, socklen_t len) {
    if (addr && len >= sizeof(struct sockaddr)) {
        if (addr->sa_family == AF_INET) {
            const struct sockaddr_in *in = (const struct sockaddr_in *)addr;
            int port = ntohs(in->sin_port);
            if (port == 27042 || port == 27043) { errno = ECONNREFUSED; return -1; }
        }
        if (addr->sa_family == AF_UNIX) {
            const char *path = ((const struct sockaddr_un *)addr)->sun_path;
            if (looks_frida(path)) { errno = ECONNREFUSED; return -1; }
        }
    }
    return o_connect ? o_connect(fd, addr, len) : -1;
}

bool anti_frida_install(void) {
    bool any = false;
    any |= hook_symbol("strstr",  (void *)my_strstr,  (void **)&o_strstr);
    any |= hook_symbol("strcmp",  (void *)my_strcmp,  (void **)&o_strcmp);
    any |= hook_symbol("connect", (void *)my_connect, (void **)&o_connect);
    LOGD("anti_frida: %s", any ? "ok" : "fail");
    return any;
}

#else

bool anti_frida_install(void) { return false; }

#endif
