// ============================================================
// touch.h - tầng touch cao cấp: tap / drag theo quỹ đạo người
//
//   touch_drag()  : kéo tâm từ `from` đi `delta` pixel trong duration_ms,
//                   chia thành nhiều event theo touch_path (cong + ease + jitter)
//   touch_tap()   : chạm 1 điểm
//   touch_cancel(): huỷ drag đang chạy (khi target chết / menu đóng)
//
// Drag chạy trên serial queue riêng để không block main thread.
// ============================================================
#pragma once

#include "common/types.h"

#ifdef __cplusplus
extern "C" {
#endif

bool touch_init(void);
bool touch_ok(void);
void touch_set_screen(float w, float h);

void touch_tap(v2_t p, float hold_ms);
void touch_down(v2_t p);
void touch_move(v2_t p);
void touch_up(v2_t p);

/* Trả false nếu drag trước chưa xong (không chồng drag) */
bool touch_drag_busy(void);
void touch_drag_cancel(void);

/* Kéo tâm. duration_ms nên 40..180 cho tự nhiên; <16 thì gần như tức thời. */
bool touch_drag(v2_t from, v2_t delta, float duration_ms, uint32_t seed);

/* Kéo với cấu hình riêng (curvature/jitter/overshoot) */
bool touch_drag_cfg(v2_t from, v2_t delta, float duration_ms, uint32_t seed,
                    float curvature, float jitter, float overshoot);

#ifdef __cplusplus
}
#endif
