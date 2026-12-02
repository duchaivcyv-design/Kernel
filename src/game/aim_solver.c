// ============================================================
// aim_solver.c
// ============================================================
#include "aim_solver.h"
#include "bone.h"
#include "util/vecmath.h"

#include <math.h>

void aim_state_reset(aim_state_t *st, uint32_t seed) {
    if (!st) return;
    st->locked_id = 0;
    st->lock_since = 0.0;
    st->locked_bone = -1;
    st->last_delta.x = st->last_delta.y = 0.f;
    st->has_target = false;
    smooth_reset(&st->smooth, seed);
}

void aim_release(aim_state_t *st) {
    if (!st) return;
    st->locked_id = 0;
    st->locked_bone = -1;
    st->has_target = false;
    st->last_delta.x = st->last_delta.y = 0.f;
}

float aim_lead_for(const cfg_t *c, float dist_m) {
    if (!c || !c->aim_pred || c->aim_lead <= 0.001f) return 0.f;
    float t = bone_lead_time(dist_m, c->aim_bullet_speed);
    return t * c->aim_lead;
}

bool aim_cand_ok(const aim_cand_t *c, v2_t cross, const cfg_t *cfg, float fov) {
    if (!c || !cfg) return false;
    if (c->dead) return false;
    if (cfg->aim_vis_only && !c->visible) return false;
    if (cfg->aim_team_check && c->team == 0) return false;  /* team 0 = cùng team (set bởi iOS layer) */
    float d = v2_dist(c->screen, cross);
    return d <= fov;
}

int aim_choose(const aim_cand_t *c, int n, v2_t cross, int screen_w, int screen_h,
               const cfg_t *cfg, aim_state_t *st, double now_s) {
    if (!c || n <= 0 || !cfg || !st) return -1;

    (void)screen_w; (void)screen_h;

    float fov = cfg->aim_fov;
    if (st->has_target) fov *= cfg->aim_lock_fov_mult;

    int   best = -1;
    float best_score = 1e30f;

    for (int i = 0; i < n; i++) {
        const aim_cand_t *cc = &c[i];
        if (!aim_cand_ok(cc, cross, cfg, fov)) continue;

        float score = v2_dist(cc->screen, cross);

        /* ưu tiên xương theo config (head = 0 điểm cộng) */
        if (cfg->aim_bone != AIMBONE_NEAREST) {
            int want = -1;
            switch (cfg->aim_bone) {
                case AIMBONE_HEAD:  want = BONE_HEAD;  break;
                case AIMBONE_NECK:  want = BONE_NECK;  break;
                case AIMBONE_CHEST: want = BONE_CHEST; break;
                case AIMBONE_SPINE: want = BONE_SPINE; break;
                case AIMBONE_HIPS:  want = BONE_HIPS;  break;
                default: break;
            }
            if (want >= 0 && cc->bone != want) score += 45.0f;  /* lệch xương ưu tiên */
        }

        /* sticky: đang giữ target thì ưu tiên giữ, tránh nhảy qua lại */
        if (st->has_target && cc->id == st->locked_id) score -= 60.0f;

        /* mục tiêu đang chạy thì trừ nhẹ (khó trúng hơn) */
        score += cc->anim * 8.0f;

        if (score < best_score) {
            best_score = score;
            best = i;
        }
    }
    if (best < 0) {
        /* mất target: nếu giữ target cũ quá aim_switch_ms thì thả */
        if (st->has_target && (now_s - st->lock_since) * 1000.0 > cfg->aim_switch_ms) {
            aim_release(st);
        }
        return -1;
    }

    /* đổi target: ghi lại mốc thời gian */
    uint32_t id = c[best].id;
    if (!st->has_target || id != st->locked_id) {
        st->locked_id = id;
        st->lock_since = now_s;
        st->has_target = true;
    }
    st->locked_bone = c[best].bone;
    return best;
}

v2_t aim_step(aim_state_t *st, v2_t cross, const aim_cand_t *target,
              const cfg_t *cfg, float dt) {
    v2_t zero = {0, 0};
    if (!st || !cfg || !target) return zero;

    v2_t delta = v2_sub(target->screen, cross);

    /* đủ gần tâm: coi như đã bám */
    if (v2_len(delta) < 0.75f) return zero;

    smooth_cfg_t sc;
    sc.smooth      = cfg->aim_smooth;
    sc.max_step    = cfg->aim_max_step * (1.0f + target->anim * 0.6f);
    sc.jitter      = cfg->aim_jitter;
    sc.reaction_ms = cfg->aim_reaction_ms;
    sc.spring_k    = (cfg->aim_smooth > 4.0f) ? 6.0f : 0.0f;
    sc.damping     = 0.55f;

    v2_t step = smooth_step(&st->smooth, delta, &sc, dt);
    st->last_delta = step;
    return step;
}

v3_t aim_world_point(const v3_t *bone_pos, const v3_t *bone_vel,
                     float dist, const cfg_t *cfg, int *out_bone) {
    v3_t z = {0, 0, 0};
    if (!bone_pos || !cfg) return z;

    float lead = aim_lead_for(cfg, dist);
    v3_t p = *bone_pos;

    if (lead > 0.0001f && bone_vel) {
        v3_t v = *bone_vel;
        float sp = v3_len(v);
        const float kMax = 22.0f;
        if (sp > kMax) v = v3_scale(v, kMax / sp);
        p = v3_add(p, v3_scale(v, lead));
    }
    if (out_bone) *out_bone = cfg->aim_bone;
    return p;
}
