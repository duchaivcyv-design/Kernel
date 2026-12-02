// ============================================================
// log.h - log có thể tắt ở build release, không lộ chuỗi ra log
// ============================================================
#pragma once

#include <stdarg.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

void ffvn_log_set_enabled(bool on);
bool ffvn_log_enabled(void);

// Mức: 0 = tắt, 1 = lỗi, 2 = info, 3 = debug
void ffvn_log_set_level(int lvl);
int  ffvn_log_level(void);

void ffvn_log(int lvl, const char *fmt, ...);

#define LOGE(...) ffvn_log(1, __VA_ARGS__)
#define LOGI(...) ffvn_log(2, __VA_ARGS__)
#define LOGD(...) ffvn_log(3, __VA_ARGS__)

#ifdef __cplusplus
}
#endif
