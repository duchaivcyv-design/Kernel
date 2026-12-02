// ============================================================
// skeleton.c
// ============================================================
#include "skeleton.h"
#include "util/vecmath.h"

/* Bảng nối xương. group: 0 thân, 1 tay, 2 chân */
static const bone_link_t g_links[SKEL_LINK_MAX] = {
    /* thân */
    { BONE_HIPS,        BONE_SPINE,       0 },
    { BONE_SPINE,       BONE_CHEST,       0 },
    { BONE_CHEST,       BONE_UPPER_CHEST, 0 },
    { BONE_UPPER_CHEST, BONE_NECK,        0 },
    { BONE_NECK,        BONE_HEAD,        0 },

    /* tay trái */
    { BONE_UPPER_CHEST, BONE_L_SHOULDER,  1 },
    { BONE_L_SHOULDER,  BONE_L_UPPER_ARM, 1 },
    { BONE_L_UPPER_ARM, BONE_L_LOWER_ARM, 1 },
    { BONE_L_LOWER_ARM, BONE_L_HAND,      1 },

    /* tay phải */
    { BONE_UPPER_CHEST, BONE_R_SHOULDER,  1 },
    { BONE_R_SHOULDER,  BONE_R_UPPER_ARM, 1 },
    { BONE_R_UPPER_ARM, BONE_R_LOWER_ARM, 1 },
    { BONE_R_LOWER_ARM, BONE_R_HAND,      1 },

    /* chân trái */
    { BONE_HIPS,        BONE_L_UPPER_LEG, 2 },
    { BONE_L_UPPER_LEG, BONE_L_LOWER_LEG, 2 },
    { BONE_L_LOWER_LEG, BONE_L_FOOT,      2 },

    /* chân phải */
    { BONE_HIPS,        BONE_R_UPPER_LEG, 2 },
    { BONE_R_UPPER_LEG, BONE_R_LOWER_LEG, 2 },
    { BONE_R_LOWER_LEG, BONE_R_FOOT,      2 },
};

int skel_link_count(void) { return (int)(sizeof(g_links) / sizeof(g_links[0])); }
const bone_link_t *skel_links(void) { return g_links; }

int skel_collect_3d(const bone_state_t *b, seg3_t *out, int cap) {
    if (!b || !out || cap <= 0) return 0;
    int n = 0;
    int lc = skel_link_count();
    for (int i = 0; i < lc && n < cap; i++) {
        const bone_link_t *l = &g_links[i];
        if (!bone_has(b, l->a) || !bone_has(b, l->b)) continue;
        out[n].a = b->pos[l->a];
        out[n].b = b->pos[l->b];
        n++;
    }
    return n;
}

int skel_project_all(const bone_state_t *b, proj_fn fn, void *ctx,
                     v2_t *pts, bool *ok) {
    if (!b || !fn || !pts || !ok) return 0;
    int n = 0;
    for (int i = 0; i < BONE_COUNT; i++) {
        ok[i] = false;
        if (!bone_has(b, (bone_id)i)) continue;
        v2_t s;
        if (fn(ctx, b->pos[i], &s)) {
            pts[i] = s;
            ok[i] = true;
            n++;
        }
    }
    return n;
}

int skel_collect_2d(const bone_state_t *b, proj_fn fn, void *ctx,
                    seg2_t *out, int cap, int group_mask) {
    if (!b || !fn || !out || cap <= 0) return 0;

    v2_t pts[BONE_COUNT];
    bool ok[BONE_COUNT];
    skel_project_all(b, fn, ctx, pts, ok);

    int n = 0;
    int lc = skel_link_count();
    for (int i = 0; i < lc && n < cap; i++) {
        const bone_link_t *l = &g_links[i];
        if (!(group_mask & (1 << l->group))) continue;
        if (!ok[l->a] || !ok[l->b]) continue;
        out[n].a = pts[l->a];
        out[n].b = pts[l->b];
        n++;
    }
    return n;
}

int skel_bounds_2d(const bone_state_t *b, proj_fn fn, void *ctx,
                   v2_t *out_min, v2_t *out_max) {
    if (!b || !fn || !out_min || !out_max) return 0;

    v2_t pts[BONE_COUNT];
    bool ok[BONE_COUNT];
    int got = skel_project_all(b, fn, ctx, pts, ok);
    if (got < 2) return 0;

    float minx = 1e30f, miny = 1e30f, maxx = -1e30f, maxy = -1e30f;
    for (int i = 0; i < BONE_COUNT; i++) {
        if (!ok[i]) continue;
        if (pts[i].x < minx) minx = pts[i].x;
        if (pts[i].y < miny) miny = pts[i].y;
        if (pts[i].x > maxx) maxx = pts[i].x;
        if (pts[i].y > maxy) maxy = pts[i].y;
    }
    if (maxx <= minx || maxy <= miny) return 0;

    /* mở rộng nhẹ vì đầu/mũi chân không có xương */
    float padx = (maxx - minx) * 0.10f;
    float pady = (maxy - miny) * 0.05f;

    out_min->x = minx - padx;
    out_min->y = miny - pady;
    out_max->x = maxx + padx;
    out_max->y = maxy + pady;
    return 1;
}

int skel_bone_screen(const bone_state_t *b, bone_id id, proj_fn fn, void *ctx,
                     v2_t *out) {
    if (!b || !fn || !out) return 0;
    bone_id real = bone_fallback(b, id);
    if (!bone_has(b, real)) return 0;
    return fn(ctx, b->pos[real], out) ? 1 : 0;
}
