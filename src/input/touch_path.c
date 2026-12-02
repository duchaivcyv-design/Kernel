// ============================================================
// touch_path.c - sinh quỹ đạo touch kiểu người
// ============================================================
#include "touch_path.h"
#include "../util/vecmath.h"

#include <string.h>
#include <math.h>

uint32_t tp_rand(uint32_t *s) {
    /* xorshift32: rẻ, đủ tốt cho mục đích này */
    uint32_t x = *s ? *s : 0x2545F491u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

float tp_randf(uint32_t *s) {
    return (float)(tp_rand(s) & 0xFFFFFF) / 16777216.0f;
}

void touch_path_defaults(touch_path_cfg_t *c) {
    if (!c) return;
    c->curvature = 0.12f;
    c->jitter    = 1.5f;
    c->overshoot = 0.06f;
    c->ease      = 0.75f;
    c->points    = 18;
}

/* ease: chậm -> nhanh -> chậm. t in 0..1 */
static float ease_curve(float t, float amount) {
    if (amount <= 0.01f) return t;
    /* smoothstep trộn với tuyến tính theo `amount` */
    float s = t * t * (3.0f - 2.0f * t);
    return t * (1.0f - amount) + s * amount;
}

/* vuông góc với hướng kéo, dùng để tạo độ cong */
static v2_t perp_dir(v2_t d) {
    float len = sqrtf(d.x * d.x + d.y * d.y);
    if (len < 1e-4f) { v2_t z = {0, 0}; return z; }
    v2_t r = { -d.y / len, d.x / len };
    return r;
}

void touch_path_build(touch_path_t *out, v2_t from, v2_t to,
                      float duration_s, uint32_t seed,
                      const touch_path_cfg_t *cfg_in) {
    if (!out) return;
    memset(out, 0, sizeof(*out));

    touch_path_cfg_t def;
    if (!cfg_in) { touch_path_defaults(&def); cfg_in = &def; }
    const touch_path_cfg_t cfg = *cfg_in;

    int n = cfg.points;
    if (n < 6) n = 6;
    if (n > TP_MAX_PTS) n = TP_MAX_PTS;
    if (duration_s < 0.008f) duration_s = 0.008f;

    v2_t d = v2_sub(to, from);
    float dist = sqrtf(d.x * d.x + d.y * d.y);
    v2_t pr = perp_dir(d);

    /* cong: lệch ngang tối đa = curvature * dist * 0.5, dấu ngẫu nhiên */
    uint32_t s = seed ? seed : 0x9E3779B9u;
    float curve_sign = (tp_randf(&s) < 0.5f) ? -1.0f : 1.0f;
    float curve_amt  = cfg.curvature * dist * 0.5f * curve_sign;

    /* overshoot: kéo quá đích 1 chút ở đoạn cuối */
    v2_t target = to;
    if (cfg.overshoot > 0.01f && dist > 8.0f) {
        v2_t dirn = v2_scale(d, 1.0f / dist);
        float os = dist * cfg.overshoot * tp_randf(&s);
        target = v2_add(to, v2_scale(dirn, os));
    }

    v2_t dd = v2_sub(target, from);

    for (int i = 0; i < n; i++) {
        float lin = (float)i / (float)(n - 1);
        float t   = ease_curve(lin, cfg.ease);

        v2_t p = v2_add(from, v2_scale(dd, t));

        /* độ cong: sin(pi * t) -> 0 ở hai đầu, max ở giữa */
        float bow = sinf(3.14159265f * t) * curve_amt;
        p = v2_add(p, v2_scale(pr, bow));

        /* jitter: nhỏ, giảm dần về cuối để điểm cuối chính xác */
        if (cfg.jitter > 0.01f) {
            float damp = 1.0f - t * 0.5f;
            float jx = (tp_randf(&s) - 0.5f) * 2.0f * cfg.jitter * damp;
            float jy = (tp_randf(&s) - 0.5f) * 2.0f * cfg.jitter * damp;
            p.x += jx;
            p.y += jy;
        }

        /* điểm cuối luôn đúng đích (không lệch) */
        float tt = t * duration_s;
        if (i == n - 1) { p = to; tt = duration_s; }

        out->pts[i].p = p;
        out->pts[i].t = tt;
    }

    out->n = n;
    out->duration = duration_s;
}

void touch_path_build_delta(touch_path_t *out, v2_t from, v2_t delta,
                            float duration_s, uint32_t seed,
                            const touch_path_cfg_t *cfg) {
    v2_t to = v2_add(from, delta);
    touch_path_build(out, from, to, duration_s, seed, cfg);
}
