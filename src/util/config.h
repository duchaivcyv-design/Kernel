// ============================================================
// config.h - toàn bộ tuỳ chọn của menu (thuần C, test được)
// ============================================================
#pragma once

#include "common/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ---------- chọn xương aim (aim bone) ---------- */
enum {
    AIMBONE_HEAD = 0,
    AIMBONE_NECK,
    AIMBONE_CHEST,
    AIMBONE_SPINE,
    AIMBONE_HIPS,
    AIMBONE_NEAREST,        /* xương gần tâm ngắm nhất trong FOV */
    AIMBONE_MODE_COUNT
};

/* ---------- chế độ aim ---------- */
enum {
    AIM_MODE_LEGIT = 0,     /* kéo tâm bằng touch (nhìn thấy tay kéo) */
    AIM_MODE_SILENT,        /* ghi đè hướng bắn 1 frame */
    AIM_MODE_COUNT
};

/* ---------- mức che giấu ---------- */
enum {
    STEALTH_OFF = 0,
    STEALTH_BASIC,          /* ẩn string + hook file/sysctl */
    STEALTH_STRONG,         /* + mprotect PROT_NONE khi đóng menu + wipe cache */
    STEALTH_PARANOID        /* + kernel: unlink dyld image, patch cs_flags */
};

typedef struct cfg {
    /* ===== AIM ===== */
    int   aim_on;
    int   aim_mode;
    int   aim_bone;             /* AIMBONE_* */
    int   aim_fallback;         /* 1 = head->neck->chest->spine->hips nếu xương không thấy */
    float aim_fov;              /* bán kính FOV, pixel màn hình */
    float aim_smooth;           /* 1..20 */
    float aim_max_step;         /* pixel / tick */
    float aim_jitter;           /* pixel nhiễu tay */
    float aim_reaction_ms;
    float aim_lead;             /* hệ số dự đoán: 0 = tắt, 1 = đúng vật lý */
    float aim_bullet_speed;     /* m/s, fallback khi không đọc được weapon */
    int   aim_vis_only;
    int   aim_team_check;
    int   aim_pred;             /* dự đoán theo vận tốc xương */
    int   aim_switch_ms;        /* thời gian giữ target trước khi đổi */
    float aim_lock_fov_mult;    /* FOV nhân thêm khi đã có target (chống nhảy) */

    /* ===== ESP ===== */
    int   esp_on;
    int   esp_box;
    int   esp_skel;             /* vẽ toàn bộ xương */
    int   esp_skel_all;         /* vẽ cả tay/chân (không chỉ cột sống) */
    int   esp_head_dot;
    int   esp_name;
    int   esp_hp;
    int   esp_dist;
    int   esp_line;
    int   esp_team_check;
    int   esp_bone_anim;        /* bám xương đang anim (tắt = dùng vị trí tĩnh) */
    float esp_max_dist;         /* mét */
    float esp_thick;

    /* ===== WEAPON ===== */
    int   no_recoil;
    int   no_spread;
    int   fast_fire;
    int   no_reload;
    int   inf_ammo;
    float fire_rate_mult;

    /* ===== MOVE ===== */
    int   speed_on;
    float speed_mul;
    float jump_mul;

    /* ===== MISC ===== */
    int   cam_fov_on;
    float cam_fov;
    int   unlock_fps;
    int   antenna;

    /* ===== STEALTH ===== */
    int   stealth;
    int   hide_strings;
    int   wipe_on_close;
    int   hide_menu_when_closed;

    /* ===== UI ===== */
    float menu_x, menu_y;       /* toạ độ tâm menu (điểm ảnh) */
    float menu_scale;
    int   menu_style;           /* 0 = tối, 1 = sáng, 2 = trong suốt */

    /* runtime (không lưu) */
    unsigned int version;
} cfg_t;

extern cfg_t g_cfg;

void cfg_defaults(cfg_t *c);
void cfg_clamp(cfg_t *c);

/* serialize "key=value\n" - trả về số byte ghi */
int  cfg_serialize(const cfg_t *c, char *buf, int cap);
/* true nếu parse được ít nhất 1 key */
int  cfg_deserialize(cfg_t *c, const char *buf);

/* tên hiển thị cho UI */
const char *cfg_bone_name(int bone);
const char *cfg_mode_name(int mode);

#ifdef __cplusplus
}
#endif
