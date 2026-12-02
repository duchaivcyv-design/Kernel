// ============================================================
// camera.h - cache ma trận camera để chiếu world -> screen
//
// Vì sao không gọi Camera.WorldToScreenPoint cho từng xương:
//   1 entity = ~20 xương, 10 entity = 200 call/frame -> 200 lần il2cpp
//   invoke, mỗi lần ~1-3us + boxing Vector3 = tụt fps rõ rệt.
//
// Ở đây mỗi frame chỉ đọc: position, rotation, fieldOfView (3 call),
// sau đó tự chiếu bằng toán thuần C (nhanh hơn ~100 lần).
// Nếu không đọc được (camera null / field đổi tên) -> fallback gọi
// WorldToScreenPoint (chậm nhưng chắc).
// ============================================================
#pragma once

#include "common/types.h"

#ifdef __cplusplus
extern "C" {
#endif

bool  camera_init(void);
bool  camera_ready(void);

/* gọi mỗi frame (hoặc mỗi 16ms) để cập nhật cache */
void  camera_tick(void);

/* world -> screen (pixel, gốc trên-trái). false nếu điểm sau camera */
bool  camera_w2s(v3_t world, v2_t *out);

/* true nếu đang dùng cache (không phải slow path) */
bool  camera_cached(void);

float camera_fov(void);
v3_t  camera_pos(void);
v2_t  camera_screen(void);
float camera_aspect(void);

/* đặt kích thước màn hình (point * scale) */
void  camera_set_screen(float w, float h);

/* đếm số lần gọi slow path (chẩn đoán) */
int   camera_slow_calls(void);

#ifdef __cplusplus
}
#endif
