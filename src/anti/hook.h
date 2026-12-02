// ============================================================
// hook.h - inline hook arm64 (không cần substrate)
//
// Vì sao tự viết: substrate/MSHookFunction để lại dấu trong memory
// (trampoline có signature đặc trưng). Ở đây trampoline tự cấp bằng mmap,
// nội dung chỉ là 4 instruction, không có magic number.
//
// arm64 hook (16 byte đầu của hàm):
//   ldr x16, #8        ; 0x58000050
//   br  x16            ; 0xD61F0200
//   .quad replacement
//
// trampoline (32 byte):
//   [16 byte gốc của hàm]
//   ldr x16, #8
//   br  x16
//   .quad target + 16
// ============================================================
#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define HOOK_MAX 64

/* Gắn hook. Trả true nếu thành công; *orig nhận con trỏ trampoline. */
bool hook_install(void *target, void *repl, void **orig);

/* Gỡ hook (khôi phục 16 byte gốc) */
bool hook_uninstall(void *target);

/* Gỡ tất cả */
void hook_uninstall_all(void);

/* Hook theo tên symbol (dlsym RTLD_DEFAULT) */
bool hook_symbol(const char *name, void *repl, void **orig);

int  hook_count(void);
bool hook_ready(void);

/* Thống kê lỗi để menu hiển thị */
int  hook_fail_count(void);

#ifdef __cplusplus
}
#endif
