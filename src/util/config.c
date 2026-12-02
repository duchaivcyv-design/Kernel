// ============================================================
// config.c - default + clamp + serialize/deserialize
// ============================================================
#include "config.h"
#include "vecmath.h"

#include <stdio.h>
#include <string.h>
#include <stdlib.h>

cfg_t g_cfg;

void cfg_defaults(cfg_t *c) {
    if (!c) return;
    memset(c, 0, sizeof(*c));

    /* AIM: mặc định "legit" - an toàn khi chơi thật */
    c->aim_on          = 0;
    c->aim_mode        = AIM_MODE_LEGIT;
    c->aim_bone        = AIMBONE_NECK;
    c->aim_fallback    = 1;
    c->aim_fov         = 120.0f;
    c->aim_smooth      = 6.0f;
    c->aim_max_step    = 28.0f;
    c->aim_jitter      = 0.35f;
    c->aim_reaction_ms = 90.0f;
    c->aim_lead        = 0.85f;
    c->aim_bullet_speed = 780.0f;
    c->aim_vis_only    = 1;
    c->aim_team_check  = 1;
    c->aim_pred        = 1;
    c->aim_switch_ms   = 420;
    c->aim_lock_fov_mult = 1.6f;

    /* ESP */
    c->esp_on          = 0;
    c->esp_box         = 1;
    c->esp_skel        = 1;
    c->esp_skel_all    = 1;
    c->esp_head_dot    = 1;
    c->esp_name        = 1;
    c->esp_hp          = 1;
    c->esp_dist        = 1;
    c->esp_line        = 0;
    c->esp_team_check  = 1;
    c->esp_bone_anim   = 1;
    c->esp_max_dist    = 300.0f;
    c->esp_thick       = 1.2f;

    /* WEAPON / MOVE: tắt hết, người dùng tự bật */
    c->fire_rate_mult  = 1.0f;
    c->speed_mul       = 1.0f;
    c->jump_mul        = 1.0f;

    /* MISC */
    c->cam_fov         = 90.0f;

    /* STEALTH: mặc định bật mạnh */
    c->stealth         = STEALTH_STRONG;
    c->hide_strings    = 1;
    c->wipe_on_close   = 1;
    c->hide_menu_when_closed = 1;

    /* UI */
    c->menu_x          = 60.0f;
    c->menu_y          = 200.0f;
    c->menu_scale      = 1.0f;
    c->menu_style      = 0;

    c->version         = 2;
}

void cfg_clamp(cfg_t *c) {
    if (!c) return;

    c->aim_mode  = ffvn_clampi(c->aim_mode, 0, AIM_MODE_COUNT - 1);
    c->aim_bone  = ffvn_clampi(c->aim_bone, 0, AIMBONE_MODE_COUNT - 1);

    c->aim_fov         = ffvn_clampf(c->aim_fov, 10.0f, 1200.0f);
    c->aim_smooth      = ffvn_clampf(c->aim_smooth, 1.0f, 20.0f);
    c->aim_max_step    = ffvn_clampf(c->aim_max_step, 2.0f, 120.0f);
    c->aim_jitter      = ffvn_clampf(c->aim_jitter, 0.0f, 3.0f);
    c->aim_reaction_ms = ffvn_clampf(c->aim_reaction_ms, 0.0f, 400.0f);
    c->aim_lead        = ffvn_clampf(c->aim_lead, 0.0f, 1.5f);
    c->aim_bullet_speed = ffvn_clampf(c->aim_bullet_speed, 100.0f, 2000.0f);
    c->aim_switch_ms   = ffvn_clampi(c->aim_switch_ms, 0, 3000);
    c->aim_lock_fov_mult = ffvn_clampf(c->aim_lock_fov_mult, 1.0f, 4.0f);

    c->esp_max_dist    = ffvn_clampf(c->esp_max_dist, 5.0f, 1000.0f);
    c->esp_thick       = ffvn_clampf(c->esp_thick, 0.4f, 4.0f);

    c->fire_rate_mult  = ffvn_clampf(c->fire_rate_mult, 0.5f, 3.0f);
    c->speed_mul       = ffvn_clampf(c->speed_mul, 1.0f, 3.0f);
    c->jump_mul        = ffvn_clampf(c->jump_mul, 1.0f, 3.0f);

    c->cam_fov         = ffvn_clampf(c->cam_fov, 60.0f, 120.0f);
    c->stealth         = ffvn_clampi(c->stealth, 0, STEALTH_PARANOID);

    c->menu_scale      = ffvn_clampf(c->menu_scale, 0.7f, 1.6f);
    c->menu_style      = ffvn_clampi(c->menu_style, 0, 2);
}

/* ---------------- serialize ---------------- */

#define PUT_I(k, v)  n += snprintf(buf + n, (size_t)(cap - n), "%s=%d\n", (k), (int)(v))
#define PUT_F(k, v)  n += snprintf(buf + n, (size_t)(cap - n), "%s=%.3f\n", (k), (double)(v))

int cfg_serialize(const cfg_t *c, char *buf, int cap) {
    if (!c || !buf || cap <= 0) return 0;
    int n = 0;

    PUT_I("aim_on", c->aim_on);
    PUT_I("aim_mode", c->aim_mode);
    PUT_I("aim_bone", c->aim_bone);
    PUT_I("aim_fallback", c->aim_fallback);
    PUT_F("aim_fov", c->aim_fov);
    PUT_F("aim_smooth", c->aim_smooth);
    PUT_F("aim_max_step", c->aim_max_step);
    PUT_F("aim_jitter", c->aim_jitter);
    PUT_F("aim_reaction_ms", c->aim_reaction_ms);
    PUT_F("aim_lead", c->aim_lead);
    PUT_F("aim_bullet_speed", c->aim_bullet_speed);
    PUT_I("aim_vis_only", c->aim_vis_only);
    PUT_I("aim_team_check", c->aim_team_check);
    PUT_I("aim_pred", c->aim_pred);
    PUT_I("aim_switch_ms", c->aim_switch_ms);
    PUT_F("aim_lock_fov_mult", c->aim_lock_fov_mult);

    PUT_I("esp_on", c->esp_on);
    PUT_I("esp_box", c->esp_box);
    PUT_I("esp_skel", c->esp_skel);
    PUT_I("esp_skel_all", c->esp_skel_all);
    PUT_I("esp_head_dot", c->esp_head_dot);
    PUT_I("esp_name", c->esp_name);
    PUT_I("esp_hp", c->esp_hp);
    PUT_I("esp_dist", c->esp_dist);
    PUT_I("esp_line", c->esp_line);
    PUT_I("esp_team_check", c->esp_team_check);
    PUT_I("esp_bone_anim", c->esp_bone_anim);
    PUT_F("esp_max_dist", c->esp_max_dist);
    PUT_F("esp_thick", c->esp_thick);

    PUT_I("no_recoil", c->no_recoil);
    PUT_I("no_spread", c->no_spread);
    PUT_I("fast_fire", c->fast_fire);
    PUT_I("no_reload", c->no_reload);
    PUT_I("inf_ammo", c->inf_ammo);
    PUT_F("fire_rate_mult", c->fire_rate_mult);

    PUT_I("speed_on", c->speed_on);
    PUT_F("speed_mul", c->speed_mul);
    PUT_F("jump_mul", c->jump_mul);

    PUT_I("cam_fov_on", c->cam_fov_on);
    PUT_F("cam_fov", c->cam_fov);
    PUT_I("unlock_fps", c->unlock_fps);
    PUT_I("antenna", c->antenna);

    PUT_I("stealth", c->stealth);
    PUT_I("hide_strings", c->hide_strings);
    PUT_I("wipe_on_close", c->wipe_on_close);
    PUT_I("hide_menu_when_closed", c->hide_menu_when_closed);

    PUT_F("menu_x", c->menu_x);
    PUT_F("menu_y", c->menu_y);
    PUT_F("menu_scale", c->menu_scale);
    PUT_I("menu_style", c->menu_style);

    return n;
}

#undef PUT_I
#undef PUT_F

/* ---------------- deserialize ---------------- */

static int key_is(const char *line, const char *k, const char **val) {
    size_t kl = strlen(k);
    if (strncmp(line, k, kl) != 0) return 0;
    if (line[kl] != '=') return 0;
    *val = line + kl + 1;
    return 1;
}

int cfg_deserialize(cfg_t *c, const char *buf) {
    if (!c || !buf) return 0;

    int hits = 0;
    const char *p = buf;
    while (*p) {
        const char *e = strchr(p, '\n');
        size_t len = e ? (size_t)(e - p) : strlen(p);

        char line[128];
        if (len < sizeof(line)) {
            memcpy(line, p, len);
            line[len] = 0;

            const char *v = NULL;
            int iv = 0;
            float fv = 0.f;

#define READ_I(k, field) \
            if (key_is(line, k, &v)) { iv = atoi(v); c->field = iv; hits++; }
#define READ_F(k, field) \
            if (key_is(line, k, &v)) { fv = (float)atof(v); c->field = fv; hits++; }

            READ_I("aim_on", aim_on)              else
            READ_I("aim_mode", aim_mode)          else
            READ_I("aim_bone", aim_bone)          else
            READ_I("aim_fallback", aim_fallback)  else
            READ_F("aim_fov", aim_fov)            else
            READ_F("aim_smooth", aim_smooth)      else
            READ_F("aim_max_step", aim_max_step)  else
            READ_F("aim_jitter", aim_jitter)      else
            READ_F("aim_reaction_ms", aim_reaction_ms) else
            READ_F("aim_lead", aim_lead)          else
            READ_F("aim_bullet_speed", aim_bullet_speed) else
            READ_I("aim_vis_only", aim_vis_only)  else
            READ_I("aim_team_check", aim_team_check) else
            READ_I("aim_pred", aim_pred)          else
            READ_I("aim_switch_ms", aim_switch_ms) else
            READ_F("aim_lock_fov_mult", aim_lock_fov_mult) else
            READ_I("esp_on", esp_on)              else
            READ_I("esp_box", esp_box)            else
            READ_I("esp_skel", esp_skel)          else
            READ_I("esp_skel_all", esp_skel_all)  else
            READ_I("esp_head_dot", esp_head_dot)  else
            READ_I("esp_name", esp_name)          else
            READ_I("esp_hp", esp_hp)              else
            READ_I("esp_dist", esp_dist)          else
            READ_I("esp_line", esp_line)          else
            READ_I("esp_team_check", esp_team_check) else
            READ_I("esp_bone_anim", esp_bone_anim) else
            READ_F("esp_max_dist", esp_max_dist)  else
            READ_F("esp_thick", esp_thick)        else
            READ_I("no_recoil", no_recoil)        else
            READ_I("no_spread", no_spread)        else
            READ_I("fast_fire", fast_fire)        else
            READ_I("no_reload", no_reload)        else
            READ_I("inf_ammo", inf_ammo)          else
            READ_F("fire_rate_mult", fire_rate_mult) else
            READ_I("speed_on", speed_on)          else
            READ_F("speed_mul", speed_mul)        else
            READ_F("jump_mul", jump_mul)          else
            READ_I("cam_fov_on", cam_fov_on)      else
            READ_F("cam_fov", cam_fov)            else
            READ_I("unlock_fps", unlock_fps)      else
            READ_I("antenna", antenna)            else
            READ_I("stealth", stealth)            else
            READ_I("hide_strings", hide_strings)  else
            READ_I("wipe_on_close", wipe_on_close) else
            READ_I("hide_menu_when_closed", hide_menu_when_closed) else
            READ_F("menu_x", menu_x)              else
            READ_F("menu_y", menu_y)              else
            READ_F("menu_scale", menu_scale)      else
            READ_I("menu_style", menu_style)

#undef READ_I
#undef READ_F
        }

        if (!e) break;
        p = e + 1;
    }

    cfg_clamp(c);
    return hits;
}

const char *cfg_bone_name(int bone) {
    switch (bone) {
        case AIMBONE_HEAD:  return "Head";
        case AIMBONE_NECK:  return "Neck";
        case AIMBONE_CHEST: return "Chest";
        case AIMBONE_SPINE: return "Spine";
        case AIMBONE_HIPS:  return "Hips";
        case AIMBONE_NEAREST: return "Nearest";
        default: return "?";
    }
}

const char *cfg_mode_name(int mode) {
    switch (mode) {
        case AIM_MODE_LEGIT:  return "Legit";
        case AIM_MODE_SILENT: return "Silent";
        default: return "?";
    }
}
