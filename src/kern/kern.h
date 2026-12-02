// ============================================================
// kern.h - lớp kernel trừu tượng (read/write kernel memory)
//
// 3 backend, tự chọn theo độ ưu tiên:
//   1. libkrw   (dylib do jailbreak cung cấp: kread/kwrite/kbase)
//   2. kfd      (libkfd: kfd_open/kfd_kread/kfd_kwrite, iOS 15-17)
//   3. user     (không có kernel: chỉ dùng được hook userland, mất stealth)
//
// Nguyên tắc: mọi hàm public đều KHÔNG crash khi backend sai.
//   Đọc/ghi qua kern_read/kern_write có kiểm tra length + alignment + range.
// ============================================================
#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    KB_NONE = 0,
    KB_USER,        /* fallback: không có kernel rw */
    KB_LIBKRW,
    KB_KFD
} kern_backend_t;

typedef struct kern_ops {
    const char  *name;
    int          prio;        /* lớn hơn = ưu tiên hơn */
    kern_backend_t id;
    bool       (*probe)(void);
    bool       (*read)(uint64_t kaddr, void *buf, size_t len);
    bool       (*write)(uint64_t kaddr, const void *buf, size_t len);
    void       (*fini)(void);
} kern_ops_t;

/* ---- đăng ký backend (gọi trong constructor của từng backend) ---- */
void kern_register(const kern_ops_t *ops);
int  kern_backend_count(void);

/* ---- vòng đời ---- */
bool kern_init(void);          /* thử từng backend, chọn cái đầu tiên probe OK */
void kern_fini(void);
bool kern_ready(void);
kern_backend_t kern_backend(void);
const char *kern_backend_name(void);

/* ---- đọc / ghi ---- */
bool     kern_read(uint64_t kaddr, void *buf, size_t len);
bool     kern_write(uint64_t kaddr, const void *buf, size_t len);

uint64_t kern_read64(uint64_t kaddr);
uint32_t kern_read32(uint64_t kaddr);
uint16_t kern_read16(uint64_t kaddr);
uint8_t  kern_read8(uint64_t kaddr);
bool     kern_write64(uint64_t kaddr, uint64_t v);
bool     kern_write32(uint64_t kaddr, uint32_t v);

/* đọc chuỗi (dừng ở NUL hoặc max-1), luôn NUL-terminate */
bool     kern_read_cstr(uint64_t kaddr, char *out, size_t max);

/* ---- kernel base / slide ---- */
uint64_t kern_base(void);
uint64_t kern_slide(void);
bool     kern_set_base(uint64_t base);
/* tự dò base từ backend (libkrw có hàm riêng), hoặc từ vnode của kernel */
bool     kern_probe_base(void);

/* ---- tiện ích ---- */
/* true nếu kaddr trông như con trỏ kernel hợp lệ (0xffff...) */
bool     kern_ptr_ok(uint64_t p);
/* cộng offset an toàn, trả 0 nếu tràn */
uint64_t kern_add(uint64_t base, uint32_t off);

/* thống kê cho menu */
typedef struct {
    int      backend;
    uint64_t reads;
    uint64_t writes;
    uint64_t fails;
    uint64_t base;
} kern_stats_t;
const kern_stats_t *kern_stats(void);
void kern_reset_stats(void);

/* tự tắt lớp kernel nếu lỗi liên tiếp (chống panic do backend chết) */
void kern_set_fail_limit(int n);

#ifdef __cplusplus
}
#endif
