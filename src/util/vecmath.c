// ============================================================
// vecmath.c
// ============================================================
#include "vecmath.h"

v3_t v3_add(v3_t a, v3_t b)   { return v3_make(a.x + b.x, a.y + b.y, a.z + b.z); }
v3_t v3_sub(v3_t a, v3_t b)   { return v3_make(a.x - b.x, a.y - b.y, a.z - b.z); }
v3_t v3_scale(v3_t a, float s){ return v3_make(a.x * s, a.y * s, a.z * s); }
v3_t v3_mul(v3_t a, v3_t b)   { return v3_make(a.x * b.x, a.y * b.y, a.z * b.z); }

float v3_dot(v3_t a, v3_t b)  { return a.x * b.x + a.y * b.y + a.z * b.z; }

v3_t v3_cross(v3_t a, v3_t b) {
    return v3_make(a.y * b.z - a.z * b.y,
                   a.z * b.x - a.x * b.z,
                   a.x * b.y - a.y * b.x);
}

float v3_len2(v3_t a) { return v3_dot(a, a); }
float v3_len(v3_t a)  { return sqrtf(v3_len2(a)); }

v3_t v3_norm(v3_t a) {
    float l = v3_len(a);
    if (l < FFVN_EPS) return v3_make(0, 0, 0);
    return v3_scale(a, 1.0f / l);
}

float v3_dist2(v3_t a, v3_t b) { return v3_len2(v3_sub(a, b)); }
float v3_dist(v3_t a, v3_t b)  { return sqrtf(v3_dist2(a, b)); }

v3_t v3_lerp(v3_t a, v3_t b, float t) {
    return v3_make(a.x + (b.x - a.x) * t,
                   a.y + (b.y - a.y) * t,
                   a.z + (b.z - a.z) * t);
}

v3_t v3_min(v3_t a, v3_t b) {
    return v3_make(a.x < b.x ? a.x : b.x,
                   a.y < b.y ? a.y : b.y,
                   a.z < b.z ? a.z : b.z);
}

v3_t v3_max(v3_t a, v3_t b) {
    return v3_make(a.x > b.x ? a.x : b.x,
                   a.y > b.y ? a.y : b.y,
                   a.z > b.z ? a.z : b.z);
}

v2_t v2_add(v2_t a, v2_t b) { v2_t r = {a.x + b.x, a.y + b.y}; return r; }
v2_t v2_sub(v2_t a, v2_t b) { v2_t r = {a.x - b.x, a.y - b.y}; return r; }
v2_t v2_scale(v2_t a, float s) { v2_t r = {a.x * s, a.y * s}; return r; }
float v2_len(v2_t a)  { return sqrtf(a.x * a.x + a.y * a.y); }
float v2_dist(v2_t a, v2_t b) {
    float dx = a.x - b.x, dy = a.y - b.y;
    return sqrtf(dx * dx + dy * dy);
}
