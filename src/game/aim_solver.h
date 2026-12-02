// ============================================================
// aim_solver.h - chọn target + dự đoán + kéo tâm kiểu người (thuần C)
//
// Luồng 1 tick:
//   1. iOS layer đẩy danh sách candidate (mỗi entity × xương ứng viên)
//   2. aim_choose()  -> chọn target (sticky + FOV + score)
//   3. aim_step()    -> tính delta pixel cần kéo (đã smooth/jitter/limit)
//   4. iOS layer     -> bơm touch hoặc ghi đè hướng bắn
// ============================================================
#pragma once

#include "util/config.h"
#include "util/smooth.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint32_t id;         /* id entity (giữ target ổn định) */
    int      bone;       /* bone_id đã resolve */
    v2_t     screen;     /* vị trí 2D của điểm aim (đã dự đoán nếu bật) */
    v2_t     screen_raw; /* vị trí 2D chưa dự đoán (để debug) */
    v3_t     world;      /* điểm aim 3D (đã dự đoán) */
    v3_t     vel;        /* vận tốc xương (m/s) */
    float    dist;       /* mét */
    float    anim;       /* 0..1 mức anim */
    int      team;
    bool     visible;
    bool     dead;
} aim_cand_t;

typedef struct {
    uint32_t   locked_id;
    double     lock_since;
    int        locked_bone;
    v2_t       last_delta;
    smooth_t   smooth;
    int        has_target;
} aim_state_t;

void aim_state_reset(aim_state_t *st, uint32_t seed);
void aim_release(aim_state_t *st);

/* lead time (giây) cho khoảng cách dist theo config */
float aim_lead_for(const cfg_t *c, float dist_m);

/* trả về index candidate tốt nhất, -1 nếu không có */
int aim_choose(const aim_cand_t *c, int n, v2_t cross, int screen_w, int screen_h,
               const cfg_t *cfg, aim_state_t *st, double now_s);

/* delta pixel cần kéo trong tick này */
v2_t aim_step(aim_state_t *st, v2_t cross, const aim_cand_t *target,
              const cfg_t *cfg, float dt);

/* true nếu candidate thoả FOV/team/visibility */
bool aim_cand_ok(const aim_cand_t *c, v2_t cross, const cfg_t *cfg, float fov);

/* điểm aim 3D cho 1 entity (dùng chung cho silent aim) */
v3_t aim_world_point(const v3_t *bone_pos, const v3_t *bone_vel,
                     float dist, const cfg_t *cfg, int *out_bone);

#ifdef __cplusplus
}
#endif
