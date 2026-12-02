// ============================================================
// anti.h - lớp chống phát hiện (userland)
//
// Thứ tự chạy (Tweak.xm gọi):
//   anti_early()    -> trước khi hook bất cứ thứ gì (dọn môi trường)
//   anti_install()  -> gắn toàn bộ hook theo mức stealth
//   anti_tick()     -> mỗi ~1s: phát hiện lại, vá lại nếu bị gỡ
//
// 3 mức (khớp cfg.stealth):
//   BASIC    : sysctl/fs/thread  (đủ để qua check đơn giản)
//   STRONG   : + frida/csops/integrity/memory (mức khuyến nghị)
//   PARANOID : + kernel (unlink dyld image, patch csflags, fake vm_region)
//
// Phần kernel nằm ở src/kern/*, anti chỉ gọi vào.
// ============================================================
#pragma once

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* bit trong installed_mask */
#define ANTI_SYSCTL    (1u << 0)
#define ANTI_PTRACE    (1u << 1)
#define ANTI_FS        (1u << 2)
#define ANTI_FRIDA     (1u << 3)
#define ANTI_JB        (1u << 4)
#define ANTI_CSOPS     (1u << 5)
#define ANTI_INTEGRITY (1u << 6)
#define ANTI_MEMORY    (1u << 7)
#define ANTI_THREAD    (1u << 8)

typedef struct {
    int      level;          /* 0..3 */
    uint32_t installed_mask;
    int      hooks;
    int      failures;
    uint64_t ticks;
    int      last_score;     /* 0..100 mức "lộ" ước lượng, càng thấp càng tốt */
    bool     kernel_layer;   /* true nếu lớp kernel đã bật */
} anti_stats_t;

void  anti_early(void);
void  anti_install(void);
void  anti_set_level(int level);
int   anti_level(void);
void  anti_tick(void);
void  anti_shutdown(void);
const anti_stats_t *anti_stats(void);

/* từng module (anti_install gọi hết) */
bool anti_sysctl_install(void);
bool anti_ptrace_install(void);
bool anti_fs_install(void);
bool anti_frida_install(void);
bool anti_jb_install(void);
bool anti_csops_install(void);
bool anti_integrity_install(void);
bool anti_memory_install(void);
bool anti_thread_install(void);

/* module phụ */
void anti_integrity_tick(void);
void anti_memory_tick(void);
void anti_fs_add_path(const char *path);      /* thêm path cần ẩn */
void anti_memory_protect_menu(bool on);       /* PROT_NONE vùng code menu */
void anti_memory_wipe_strings(void);          /* xoá chuỗi dễ bị quét */
void anti_thread_settle(void);                /* đặt tên thread an toàn */

/* true nếu path nằm trong danh sách cần ẩn */
bool anti_fs_path_hidden(const char *path);

/* sự kiện: menu đóng/mở */
void anti_on_menu_open(void);
void anti_on_menu_close(void);

#ifdef __cplusplus
}
#endif
