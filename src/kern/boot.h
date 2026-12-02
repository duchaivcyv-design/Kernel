// ============================================================
// boot.h - khởi động lớp "deep hide" (kernel assisted)
//
// Trả về số bước đã áp thành công (0..6). 0 = chỉ userland.
// Menu hiển thị số này ở tab Hidden -> "Hidden images / Backend / Base".
//
// Thứ tự bắt buộc:
//   1. nạp offset (file)          -> koff_load_file
//   2. kern_init                  -> chọn backend (libkrw / kfd)
//   3. kproc_verify_offsets       -> xác nhận offset đúng (task->proc khép vòng)
//   4. csflag_grant_self          -> p_csflags "sạch"
//   5. hide_all_images            -> bỏ dylib khỏi dyld image list
//   6. hide_vm_region(module)     -> giấu vm_map_entry
// ============================================================
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* đường dẫn file offset trên thiết bị */
#define KOFF_PATH_1 "/var/mobile/Library/Preferences/ffvn.koff"
#define KOFF_PATH_2 "/var/jb/var/mobile/Library/Preferences/ffvn.koff"

int  kern_boot_stealth(void);
bool kern_stealth_active(void);
void kern_stealth_stop(void);

/* địa chỉ load của module này (dùng để hide vùng nhớ) */
uint64_t kern_module_base(void);
uint64_t kern_module_size(void);

#ifdef __cplusplus
}
#endif
