// ============================================================
// touch_path.h - sinh đường kéo tay người (thuần C, test được)
//
// Vì sao cần: anti-cheat phân tích quỹ đạo touch.
//   - đường thẳng tuyệt đối + vận tốc không đổi = bot
//   - nhảy tức thời (1 event) rồi đứng yên = snap
//   - mọi lần kéo giống hệt nhau = macro
//
// Ở đây:
//   - đường cong nhẹ (perpendicular offset ngẫu nhiên)
//   - ease-in/ease-out (chậm ở đầu, nhanh giữa, chậm ở cuối)
//   - jitter nhỏ mỗi điểm
//   - overshoot nhẹ rồi chỉnh lại (giống tay thật)
//   - RNG riêng, seed khác mỗi lần kéo
// ============================================================
#pragma once

#include "common/types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define TP_MAX_PTS 48

typedef struct {
    v2_t  p;
    float t;      /* giây, tính từ lúc bắt đầu kéo */
} touch_pt_t;

typedef struct {
    touch_pt_t pts[TP_MAX_PTS];
    int   n;
    float duration;   /* tổng thời gian (giây) */
} touch_path_t;

typedef struct {
    float curvature;   /* 0..1: độ cong ngang (0 = thẳng) */
    float jitter;      /* pixel: nhiễu mỗi điểm */
    float overshoot;   /* 0..1: vượt đích rồi quay lại */
    float ease;        /* 0..1: mức ease-in/out */
    int   points;      /* số điểm muốn có (clamp 6..TP_MAX_PTS) */
} touch_path_cfg_t;

void touch_path_defaults(touch_path_cfg_t *c);

/* Sinh đường kéo từ `from` tới `to` (toạ độ màn hình, pixel). */
void touch_path_build(touch_path_t *out, v2_t from, v2_t to,
                      float duration_s, uint32_t seed,
                      const touch_path_cfg_t *cfg);

/* Đường kéo tâm aim: chỉ cần delta pixel, gốc là tâm màn hình */
void touch_path_build_delta(touch_path_t *out, v2_t from, v2_t delta,
                            float duration_s, uint32_t seed,
                            const touch_path_cfg_t *cfg);

/* LCG expose để test */
uint32_t tp_rand(uint32_t *state);
float    tp_randf(uint32_t *state);

#ifdef __cplusplus
}
#endif
