// ============================================================
// smooth.c
// ============================================================
#include "smooth.h"
#include "vecmath.h"

static inline uint32_t lcg(uint32_t *st) {
    *st = (*st) * 1664525u + 1013904223u;
    return *st;
}

void smooth_seed(smooth_t *s, uint32_t seed) {
    if (!s) return;
    s->rng = seed ? seed : 0x9E3779B9u;
}

void smooth_reset(smooth_t *s, uint32_t seed) {
    if (!s) return;
    s->cur.x = s->cur.y = 0.f;
    s->t = 0.f;
    s->vx = s->vy = 0.f;
    s->reaction = 0.f;
    s->elapsed = 0.f;
    smooth_seed(s, seed);
}

float smooth_rand(smooth_t *s) {
    if (!s) return 0.5f;
    return (float)(lcg(&s->rng) >> 8) / 16777216.0f;
}

v2_t smooth_step(smooth_t *s, v2_t delta, const smooth_cfg_t *cfg, float dt) {
    v2_t out = {0, 0};
    if (!s || !cfg) return out;
    if (dt <= 0.f) dt = 1.0f / 60.0f;

    s->elapsed += dt;

    /* 1. reaction delay: đợi vài chục ms mới bắt đầu kéo (giống người thấy rồi mới phản ứng) */
    float need = cfg->reaction_ms / 1000.0f;
    if (need > 0.f) {
        if (s->reaction < need) {
            s->reaction += dt;
            return out;
        }
    }

    float k = cfg->smooth < 1.0f ? 1.0f : cfg->smooth;

    v2_t step;
    if (cfg->spring_k > 0.01f) {
        /* 2a. spring-damper: mượt nhưng không overshoot quá tay */
        float kk = cfg->spring_k / k;
        float dd = cfg->damping > 0.f ? cfg->damping : 0.75f;
        s->vx += (delta.x * kk - s->vx * dd) * dt * 8.0f;
        s->vy += (delta.y * kk - s->vy * dd) * dt * 8.0f;
        step.x = s->vx * dt;
        step.y = s->vy * dt;
    } else {
        /* 2b. ease-out: giảm tốc dần về đích */
        float frac = 1.0f - expf(-dt * (6.0f / k));
        step.x = delta.x * frac;
        step.y = delta.y * frac;
    }

    /* 3. giới hạn bước -> không snap 180 độ một frame */
    float mag = v2_len(step);
    float cap = cfg->max_step > 0.f ? cfg->max_step : 40.f;
    if (mag > cap && mag > FFVN_EPS) step = v2_scale(step, cap / mag);

    /* 4. jitter: nhiễu tay nhỏ, khác nhau mỗi frame */
    float j = cfg->jitter;
    if (j > 0.01f) {
        step.x += (smooth_rand(s) - 0.5f) * 2.0f * j;
        step.y += (smooth_rand(s) - 0.5f) * 2.0f * j;
    }

    s->cur = v2_add(s->cur, step);
    return step;
}
