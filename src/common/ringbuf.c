// ============================================================
// ringbuf.c
// ============================================================
#include "ringbuf.h"
#include "util/vecmath.h"

#include <string.h>

void rb3_reset(rb3_t *r) {
    if (!r) return;
    memset(r, 0, sizeof(*r));
    r->head = -1;
}

void rb3_push(rb3_t *r, v3_t p, float now_s) {
    if (!r) return;
    int idx = (r->head + 1) % RB_CAP;
    r->v[idx] = p;
    r->t[idx] = now_s;
    r->head = idx;
    if (r->count < RB_CAP) r->count++;
}

v3_t rb3_latest(const rb3_t *r) {
    v3_t z = {0, 0, 0};
    if (!r || r->head < 0 || r->count <= 0) return z;
    return r->v[r->head];
}

int rb3_count(const rb3_t *r) {
    return r ? r->count : 0;
}

v3_t rb3_velocity(const rb3_t *r) {
    v3_t z = {0, 0, 0};
    if (!r || r->count < 2) return z;

    int first = (r->head - (r->count - 1) + RB_CAP * 2) % RB_CAP;
    int last  = r->head;

    float dt = r->t[last] - r->t[first];
    if (dt < 1e-4f) return z;

    v3_t d = v3_sub(r->v[last], r->v[first]);
    return v3_scale(d, 1.0f / dt);
}

v3_t rb3_velocity_ema(const rb3_t *r, float alpha, v3_t *state) {
    v3_t z = {0, 0, 0};
    if (!r || !state || r->count < 2) return state ? *state : z;

    int prev = (r->head - 1 + RB_CAP) % RB_CAP;
    int last = r->head;

    float dt = r->t[last] - r->t[prev];
    if (dt < 1e-4f) return *state;

    v3_t inst = v3_scale(v3_sub(r->v[last], r->v[prev]), 1.0f / dt);
    if (alpha < 0.f) alpha = 0.f;
    if (alpha > 1.f) alpha = 1.f;

    state->x += (inst.x - state->x) * alpha;
    state->y += (inst.y - state->y) * alpha;
    state->z += (inst.z - state->z) * alpha;
    return *state;
}

v3_t rb3_extrapolate(const rb3_t *r, float dt) {
    v3_t base = rb3_latest(r);
    if (dt <= 0.f) return base;
    v3_t v = rb3_velocity(r);
    // Chặn vận tốc phi lý (teleport / respawn / lag spike)
    float sp = v3_len(v);
    const float kMaxSpeed = 25.0f;   // m/s, nhanh hơn mọi animation chạy của FF
    if (sp > kMaxSpeed) v = v3_scale(v, kMaxSpeed / sp);
    if (sp < 0.05f) return base;     // đứng yên thì đừng ngoại suy (tránh trôi)
    return v3_add(base, v3_scale(v, dt));
}
