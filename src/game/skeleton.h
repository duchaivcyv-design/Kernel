// ============================================================
// skeleton.h - đồ thị xương để vẽ ESP skeleton (thuần C)
//  - Bảng nối xương: cột sống, tay, chân (giống hình người)
//  - Chiếu 3D -> 2D bằng callback (để không phụ thuộc UIKit/il2cpp)
// ============================================================
#pragma once

#include "bone.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct { v3_t a, b; } seg3_t;

typedef struct {
    bone_id a;
    bone_id b;
    int     group;   /* 0 = thân, 1 = tay, 2 = chân */
} bone_link_t;

#define SKEL_LINK_MAX 24

/* callback chiếu world -> screen; trả 0 nếu thất bại (sau camera) */
typedef int (*proj_fn)(void *ctx, v3_t world, v2_t *out);

int  skel_link_count(void);
const bone_link_t *skel_links(void);

/* thu thập đoạn 3D (chỉ đoạn có đủ 2 đầu xương) */
int skel_collect_3d(const bone_state_t *b, seg3_t *out, int cap);

/* chiếu toàn bộ xương; pts[i] hợp lệ nếu ok[i] */
int skel_project_all(const bone_state_t *b, proj_fn fn, void *ctx,
                     v2_t *pts, bool *ok);

/* đoạn 2D để vẽ */
int skel_collect_2d(const bone_state_t *b, proj_fn fn, void *ctx,
                    seg2_t *out, int cap, int group_mask);

/* bounding box 2D của bộ xương (dùng vẽ box nếu không có collider) */
int skel_bounds_2d(const bone_state_t *b, proj_fn fn, void *ctx,
                   v2_t *out_min, v2_t *out_max);

/* vị trí 2D của 1 xương (đã fallback) */
int skel_bone_screen(const bone_state_t *b, bone_id id, proj_fn fn, void *ctx,
                     v2_t *out);

#ifdef __cplusplus
}
#endif
