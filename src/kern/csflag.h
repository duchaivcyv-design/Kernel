// ============================================================
// csflag.h - code signing flags của process
//
// Khi chạy tweak trên app đã ký, process của game có csflags bình thường.
// Một số anti-cheat đọc p_csflags của *chính process đang chạy* hoặc của
// process khác để tìm dấu hiệu inject (CS_HARD, CS_KILL, CS_RESTRICT,
// thiếu CS_VALID / CS_PLATFORM).
//
// Ở đây: bật các bit "trông như app hệ thống đã ký chuẩn", tắt bit chặn.
// ============================================================
#pragma once

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Một số bit quan trọng của p_csflags (bsd/sys/codesign.h) */
#define CS_VALID        0x00000001u
#define CS_HARD         0x00000100u
#define CS_KILL         0x00000200u
#define CS_RESTRICT     0x00000800u
#define CS_ENFORCEMENT  0x00001000u
#define CS_REQUIRE_LV   0x00002000u
#define CS_ENTITLEMENTS_VALIDATED 0x00004000u
#define CS_RUNTIME      0x00010000u
#define CS_DYLD_PLATFORM 0x00020000u
#define CS_PLATFORM_BINARY 0x04000000u
#define CS_DEBUGGED     0x10000000u

/* bật CS_VALID | CS_PLATFORM_BINARY | CS_DYLD_PLATFORM, tắt CS_DEBUGGED */
uint32_t csflag_wanted(void);

/* áp cho chính process */
bool csflag_grant_self(void);

/* áp cho 1 proc bất kỳ (dùng khi ẩn process khác) */
bool csflag_apply(uint64_t proc, uint32_t flags);

/* đọc lại để verify */
bool csflag_verify_self(uint32_t *out);

/* lưu bản gốc để khôi phục khi user tắt stealth */
bool csflag_restore(void);

#ifdef __cplusplus
}
#endif
