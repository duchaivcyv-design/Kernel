// ============================================================
// entity.h - pool entity + trạng thái chung
// ============================================================
#pragma once

#include "bone.h"

#ifdef __cplusplus
extern "C" {
#endif

#define ENT_MAX 96

typedef struct {
    void        *obj;        /* Il2CppObject* của entity/player */
    bone_state_t bones;

    v3_t  pos;               /* vị trí chân (world) */
    v3_t  head;              /* vị trí đầu (world, đã anim) */
    float hp, maxhp;
    float dist;              /* mét tới local player */
    int   team;
    uint32_t id;             /* id nội bộ để giữ target ổn định */

    bool  visible;           /* có nhìn thấy (raycast/nameplate) */
    bool  dead;
    bool  is_local;
    bool  bones_ok;
    uint32_t last_seen_frame;
} ent_t;

typedef struct {
    ent_t   items[ENT_MAX];
    int     count;
    ent_t  *local;
    uint32_t frame;
} ent_pool_t;

extern ent_pool_t g_pool;

void   ent_pool_reset(ent_pool_t *p);
ent_t *ent_pool_alloc(ent_pool_t *p);
ent_t *ent_pool_find(ent_pool_t *p, void *obj);
void   ent_pool_gc(ent_pool_t *p, uint32_t frame, uint32_t max_age);
int    ent_pool_sort_by_dist(ent_pool_t *p);

#ifdef __cplusplus
}
#endif
