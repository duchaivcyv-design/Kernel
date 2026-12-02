// ============================================================
// aimbot.m - chọn target + kéo tâm / silent aim
//
// Luồng 1 tick:
//   1. Với mỗi entity: chọn xương theo cfg (có fallback), lấy điểm aim
//      = vị trí xương + vận tốc * lead (bone_aim_point)
//   2. Chiếu điểm đó lên màn hình (camera cache)
//   3. aim_choose() -> target (sticky, FOV, ưu tiên gần tâm)
//   4. aim_step()   -> delta pixel (smooth + jitter + max_step)
//   5. LEGIT  : touch_drag() kéo tâm theo quỹ đạo người
//      SILENT : ghi m_vAimDir của local player = hướng tới target
// ============================================================
#import <Foundation/Foundation.h>

#include "aimbot.h"
#include "aim_solver.h"
#include "bone_ios.h"
#include "camera.h"
#include "entity.h"
#include "il2cpp.h"
#include "layout.h"
#include "common/log.h"

#include <string.h>
#include <math.h>
#include "common/timing.h"
#include "util/config.h"
#include "util/vecmath.h"
#include "input/touch.h"
#include "ui/ui.h"

static aim_state_t  g_st;
static aim_diag_t   g_diag;
static bool         g_inited = false;
static bool         g_silent = false;

/* silent aim cache */
static il2_class_t  g_kPlayer;
static il2_fcache_t g_fAimDir;
static int          g_silent_writes = 0;

const aim_diag_t *aim_diag(void) { return &g_diag; }

bool aim_init(void) {
    if (g_inited) return true;
    aim_state_reset(&g_st, (uint32_t)((uint64_t)ffvn_now_ms() & 0xFFFFFFFFu));
    g_kPlayer = il2_class("", CLS_LOCAL_PLAYER);
    if (g_kPlayer) il2_cache_resolve(g_kPlayer, FLD_LP_AIMDIR, &g_fAimDir);
    g_inited = true;
    LOGI("aim: init ok (silent field %s)", g_fAimDir.ok ? "ok" : "missing");
    return true;
}

void aim_reset_state(void) {
    aim_state_reset(&g_st, (uint32_t)((uint64_t)ffvn_now_ms() & 0xFFFFFFFFu));
    memset(&g_diag, 0, sizeof(g_diag));
}

void aim_silent_set(bool on) { g_silent = on; }

/* chuyển cfg.aim_bone -> bone_id */
static bone_id cfg_bone(void) {
    switch (g_cfg.aim_bone) {
        case AIMBONE_HEAD:  return BONE_HEAD;
        case AIMBONE_NECK:  return BONE_NECK;
        case AIMBONE_CHEST: return BONE_CHEST;
        case AIMBONE_SPINE: return BONE_SPINE;
        case AIMBONE_HIPS:  return BONE_HIPS;
        default:            return BONE_HEAD;
    }
}

/* xương gần tâm ngắm nhất trong các xương chính */
static bone_id nearest_bone(const bone_state_t *b, v2_t cross, int *out_idx) {
    static const bone_id cand[] = { BONE_HEAD, BONE_NECK, BONE_CHEST, BONE_SPINE, BONE_HIPS };
    bone_id best = BONE_HEAD;
    float bestd = 1e9f;
    int besti = 0;
    for (int i = 0; i < 5; i++) {
        v2_t s;
        if (!bone_has(b, cand[i])) continue;
        if (!camera_w2s(bone_pos(b, cand[i]), &s)) continue;
        float d = v2_dist(s, cross);
        if (d < bestd) { bestd = d; best = cand[i]; besti = i; }
    }
    if (out_idx) *out_idx = besti;
    return best;
}

void aim_frame(void) {
    if (!g_inited && !aim_init()) return;
    if (!g_cfg.aim_on) return;
    if (!camera_ready() && !camera_init()) return;

    double now = ffvn_now_s();
    v2_t cross = { ui_screen_w() * 0.5f, ui_screen_h() * 0.5f };

    static aim_cand_t cand[ENT_MAX];
    int n = 0;

    for (int i = 0; i < g_pool.count && i < ENT_MAX; i++) {
        ent_t *e = &g_pool.items[i];
        if (!e->obj || e->is_local || e->dead) continue;
        if (!e->bones_ok) continue;
        if (g_cfg.aim_vis_only && !e->visible) continue;

        bone_id want = cfg_bone();
        int near_idx = 0;
        if (g_cfg.aim_bone == AIMBONE_NEAREST)
            want = nearest_bone(&e->bones, cross, &near_idx);
        if (!bone_has(&e->bones, want)) {
            if (!g_cfg.aim_fallback) continue;
            want = bone_fallback(&e->bones, want);
            if (!bone_has(&e->bones, want)) continue;
        }

        float lead = 0.0f;
        if (g_cfg.aim_pred)
            lead = bone_lead_time(e->dist, g_cfg.aim_bullet_speed) * g_cfg.aim_lead;

        v3_t wp = bone_aim_point(&e->bones, want, lead);
        v3_t wp_raw = bone_pos(&e->bones, want);

        v2_t sp, sp_raw;
        if (!camera_w2s(wp, &sp)) continue;
        if (!camera_w2s(wp_raw, &sp_raw)) sp_raw = sp;

        aim_cand_t *c = &cand[n++];
        memset(c, 0, sizeof(*c));
        c->id         = e->id;
        c->bone       = (int)want;
        c->screen     = sp;
        c->screen_raw = sp_raw;
        c->world      = wp;
        c->vel        = bone_vel(&e->bones, want);
        c->dist       = e->dist;
        c->anim       = bone_anim_amount(&e->bones);
        c->team       = e->team;
        c->visible    = e->visible;
        c->dead       = e->dead;
    }

    g_diag.candidates = n;

    int idx = aim_choose(cand, n, cross, (int)ui_screen_w(), (int)ui_screen_h(),
                         &g_cfg, &g_st, now);
    if (idx < 0) {
        g_diag.has_target = 0;
        return;
    }

    aim_cand_t *t = &cand[idx];
    g_diag.has_target = 1;
    g_diag.last_dist  = t->dist;
    g_diag.bone       = t->bone;

    float dt = ffvn_dt();
    v2_t delta = aim_step(&g_st, cross, t, &g_cfg, dt);
    g_diag.last_delta_x = delta.x;
    g_diag.last_delta_y = delta.y;

    if (fabsf(delta.x) < 0.4f && fabsf(delta.y) < 0.4f) return;

    bool silent = (g_cfg.aim_mode == AIM_MODE_SILENT) || g_silent;

    if (silent) {
        /* silent: ghi hướng bắn; không di chuyển tâm nhìn */
        /* lấy local player object từ pool (đã đọc mỗi frame) */
        ent_t *lp = g_pool.local;
        if (!lp || !lp->obj || !g_fAimDir.ok) return;

        v3_t from = camera_pos();
        v3_t dir = v3_norm(v3_sub(t->world, from));
        il2_set_v3(lp->obj, g_fAimDir.off, dir);
        g_silent_writes++;
        g_diag.silent_writes = g_silent_writes;
        return;
    }

    /* legit: kéo tâm theo quỹ đạo người */
    float dur = 1000.0f / 90.0f;            /* 1 tick */
    float mult = ffvn_clampf(2.2f / g_cfg.aim_smooth, 0.15f, 1.4f);
    dur *= mult;
    if (dur < 16.0f) dur = 16.0f;

    if (touch_drag(cross, delta, dur, (uint32_t)((uint64_t)ffvn_now_ms() & 0xFFFFFFFFu))) {
        g_diag.drags++;
    }
}
