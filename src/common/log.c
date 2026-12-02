// ============================================================
// log.c - khi build release: level mặc định 0 => mọi LOG* thành no-op
// ============================================================
#include "log.h"

#if defined(__APPLE__)
#include <os/log.h>
#include <stdio.h>
#else
#include <stdio.h>
#endif

static bool g_enabled = true;
static int  g_level   = 2;

void ffvn_log_set_enabled(bool on) { g_enabled = on; }
bool ffvn_log_enabled(void)        { return g_enabled && g_level > 0; }
void ffvn_log_set_level(int lvl)   { g_level = lvl; }
int  ffvn_log_level(void)          { return g_level; }

void ffvn_log(int lvl, const char *fmt, ...) {
    if (!g_enabled || g_level <= 0 || lvl > g_level) return;

    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    if (n <= 0) return;
    if (n > (int)sizeof(buf) - 1) n = (int)sizeof(buf) - 1;

    // Không dùng %s "ffvn" trực tiếp trong format để tránh lộ tên khi bị quét string;
    // tên ngắn + đã obfuscate ở nơi gọi.
#if defined(__APPLE__)
    os_log_with_type(OS_LOG_DEFAULT, lvl == 1 ? OS_LOG_TYPE_ERROR : OS_LOG_TYPE_DEFAULT,
                     "[%{public}s] %{public}s", "m", buf);
#else
    fprintf(stderr, "[m] %s\n", buf);
#endif
}
