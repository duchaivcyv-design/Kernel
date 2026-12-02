// ============================================================
// ui.h - API C cho menu (Tweak.xm và các module .c gọi được)
// ============================================================
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* tạo cửa sổ + nút nổi; gọi sau khi app đã có keyWindow */
bool ui_init(void);
void ui_show(bool on);
void ui_toggle(void);
bool ui_visible(void);

/* dựng lại toàn bộ bảng (sau khi load config) */
void ui_reload(void);

/* dòng trạng thái dưới header: "bind ok | 12 ent | 87 fps" */
void ui_set_status(const char *text);
void ui_toast(const char *text);          /* hiện 1.5s rồi mất */

/* kích thước màn hình point */
float ui_screen_w(void);
float ui_screen_h(void);

/* cập nhật số liệu cho tab Status (gọi mỗi 250ms từ game_loop) */
void ui_tick(void);

#ifdef __cplusplus
}
#endif
