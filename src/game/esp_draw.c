// ============================================================
// esp_draw.c
// ============================================================
#include "esp_draw.h"
#include "util/vecmath.h"

int esp_should_draw(const ent_t *e, const cfg_t *cfg, v2_t cross, float screen_h) {
    (void)cross;
    if (!e || !cfg) return 0;
    if (e->is_local) return 0;
    if (e->dead || e->hp <= 0.5f) return 0;
    if (cfg->esp_team_check && e->team == 0) return 0;
    if (e->dist > cfg->esp_max_dist) return 0;
    if (screen_h <= 0.f) return 0;
    return 1;
}

int esp_build_item(const ent_t *e, const cfg_t *cfg, proj_fn fn, void *ctx,
                   v2_t cross, float screen_h, esp_item_t *out) {
    (void)cross;
    if (!e || !cfg || !fn || !out) return 0;
    if (!esp_should_draw(e, cfg, cross, screen_h)) return 0;

    out->nseg = 0;
    out->head_ok = false;
    out->bb_ok = false;
    out->dist = e->dist;
    out->visible = e->visible;
    out->dead = e->dead;
    out->is_local = e->is_local;
    out->hp_ratio = (e->maxhp > 0.01f) ? ffvn_clampf(e->hp / e->maxhp, 0.f, 1.f) : 1.0f;

    /* box từ bounding box xương */
    if (skel_bounds_2d(&e->bones, fn, ctx, &out->bb_min, &out->bb_max))
        out->bb_ok = true;

    /* nếu không có xương: box dựng từ chân + đầu */
    if (!out->bb_ok) {
        v2_t f, h;
        if (fn(ctx, e->pos, &f) && fn(ctx, e->head, &h)) {
            float w = fabsf(f.y - h.y) * 0.45f;
            float cx = (f.x + h.x) * 0.5f;
            out->bb_min.x = cx - w;
            out->bb_min.y = h.y < f.y ? h.y : f.y;
            out->bb_max.x = cx + w;
            out->bb_max.y = h.y < f.y ? f.y : h.y;
            if (out->bb_max.y - out->bb_min.y > 4.f) out->bb_ok = true;
        }
    }

    if (cfg->esp_skel) {
        int mask = 1;                 /* thân luôn vẽ */
        if (cfg->esp_skel_all) mask = 0x7;  /* + tay + chân */
        out->nseg = skel_collect_2d(&e->bones, fn, ctx, out->segs,
                                    SKEL_LINK_MAX, mask);
    }

    if (cfg->esp_head_dot) {
        out->head_ok = skel_bone_screen(&e->bones, BONE_HEAD, fn, ctx, &out->head) != 0;
        if (!out->head_ok) out->head_ok = fn(ctx, e->head, &out->head) ? 1 : 0;
    }

    return (out->nseg > 0 || out->bb_ok || out->head_ok) ? 1 : 0;
}

int esp_build_all(ent_pool_t *p, const cfg_t *cfg, proj_fn fn, void *ctx,
                  v2_t cross, float screen_h, esp_item_t *out, int cap) {
    if (!p || !cfg || !fn || !out || cap <= 0) return 0;
    int n = 0;
    for (int i = 0; i < ENT_MAX && n < cap; i++) {
        ent_t *e = &p->items[i];
        if (!e->obj) continue;
        if (esp_build_item(e, cfg, fn, ctx, cross, screen_h, &out[n])) n++;
    }
    return n;
}
