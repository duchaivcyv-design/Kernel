// ============================================================
// vecmath.h - vector 2/3 chiều thuần C (test được trên Linux)
// ============================================================
#pragma once

#include "common/types.h"

#include <math.h>

#ifdef __cplusplus
extern "C" {
#endif

static inline v3_t v3_make(float x, float y, float z) { v3_t r = {x, y, z}; return r; }
static inline v2_t v2_make(float x, float y)          { v2_t r = {x, y};    return r; }

v3_t  v3_add(v3_t a, v3_t b);
v3_t  v3_sub(v3_t a, v3_t b);
v3_t  v3_scale(v3_t a, float s);
v3_t  v3_mul(v3_t a, v3_t b);
float v3_dot(v3_t a, v3_t b);
v3_t  v3_cross(v3_t a, v3_t b);
float v3_len(v3_t a);
float v3_len2(v3_t a);
v3_t  v3_norm(v3_t a);
float v3_dist(v3_t a, v3_t b);
float v3_dist2(v3_t a, v3_t b);
v3_t  v3_lerp(v3_t a, v3_t b, float t);
v3_t  v3_min(v3_t a, v3_t b);
v3_t  v3_max(v3_t a, v3_t b);

v2_t  v2_add(v2_t a, v2_t b);
v2_t  v2_sub(v2_t a, v2_t b);
v2_t  v2_scale(v2_t a, float s);
float v2_len(v2_t a);
float v2_dist(v2_t a, v2_t b);

static inline float ffvn_clampf(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}
static inline float ffvn_lerpf(float a, float b, float t) {
    return a + (b - a) * t;
}
static inline int ffvn_clampi(int v, int lo, int hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}
static inline float ffvn_deg2rad(float d) { return d * 0.01745329252f; }

#ifdef __cplusplus
}
#endif
