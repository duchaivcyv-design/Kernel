// ============================================================
// hide.h - lớp "ẩn" mức kernel
//
//   hide_dylib_image()  : bỏ dylib của ta khỏi dyld_all_image_infos
//                         (xoá bằng cách swap với phần tử cuối + giảm count,
//                          giữ nguyên mảng nên không làm hỏng con trỏ)
//   hide_thread()       : đổi tên thread + bỏ tên lạ khỏi thread list (nếu có offset)
//   hide_all()          : chạy cả cụm, trả số mục đã ẩn
//
// Tất cả đều "best effort": thiếu offset -> false, không panic.
// ============================================================
#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Ẩn 1 image theo phần cuối path (so khớp chứa chuỗi). vd: "FFVNMenu.dylib" */
bool hide_dylib_image(const char *name_part);

/* Ẩn toàn bộ image có path chứa "FFVN" hoặc "libmenu" */
int  hide_all_images(void);

/* Ẩn vùng nhớ chứa địa chỉ va (gọi vmfake_scrub + hide_entry) */
bool hide_vm_region(uint64_t va, size_t len);

/* Ẩn thread hiện tại: đổi tên về tên hệ thống + xoá khỏi danh sách nếu có offset */
bool hide_thread(void);

/* Đếm số image hiện có trong dyld_all_image_infos (đọc kernel) */
int  hide_image_count(void);

/* Thống kê */
typedef struct {
    int images_hidden;
    int regions_hidden;
    int threads_hidden;
    int last_count_before;
    int last_count_after;
} hide_stats_t;

const hide_stats_t *hide_stats(void);

#ifdef __cplusplus
}
#endif
