// ============================================================
// hid_event.h - bơm touch xuống digitizer (không dùng UIEvent)
//
// Vì sao không dùng UIEvent: UIEvent bị UIKit đánh dấu "synthetic" ở một
// số bản iOS và cần chạy trên main thread. Đi qua IOHIDEventSystemClient
// giống hệt cảm ứng thật ở tầng IOKit, game đọc được bằng Unity Input.
// ============================================================
#pragma once

#include "common/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* 0 = chưa thử, 1 = OK, -1 = fail */
bool hid_init(void);
bool hid_ready(void);

/* kích thước màn hình (point) để chuẩn hoá toạ độ; mặc định lấy UIScreen */
void hid_set_screen_size(float w, float h);

/* phase: 0 = begin (touch down), 1 = move, 2 = end (touch up) */
void hid_inject(int phase, v2_t p);

void hid_begin(v2_t p);
void hid_move(v2_t p);
void hid_end(v2_t p);

/* chạm nhanh (down + up sau hold_ms) */
void hid_tap(v2_t p, float hold_ms);

/* vuốt tuyến tính (dùng cho test, aim dùng touch_path) */
void hid_swipe(v2_t from, v2_t to, float duration_ms);

#ifdef __cplusplus
}
#endif
