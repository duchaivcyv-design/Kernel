// ============================================================
// smooth.h - làm mượt kiểu người: ease + spring + jitter + reaction delay
//   Mục đích: đường kéo tâm không bao giờ là đường thẳng hoàn hảo
//   (anti-cheat soi "perfect straight snap" rất dễ)
// ============================================================
#pragma once

#include "common/types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    v2_t  cur;          // offset hiện tại đang kéo (pixel)
    float t;            // thời gian trong pha
    float vx, vy;       // vận tốc cho spring
    uint32_t rng;       // LCG state
    float reaction;     // giây, delay phản ứng
    float elapsed;      // đồng hồ pha
} smooth_t;

typedef struct {
    float smooth;       // 1 = bám ngay, 10 = rất mượt
    float max_step;     // pixel / tick
    float jitter;       // biên độ nhiễu (pixel)
    float reaction_ms;  // delay phản ứng
    float spring_k;     // 0 = dùng ease, >0 = dùng spring
    float damping;
} smooth_cfg_t;

void  smooth_reset(smooth_t *s, uint32_t seed);
v2_t  smooth_step(smooth_t *s, v2_t delta, const smooth_cfg_t *cfg, float dt);
float smooth_rand(smooth_t *s);            // 0..1
void  smooth_seed(smooth_t *s, uint32_t seed);

#ifdef __cplusplus
}
#endif
