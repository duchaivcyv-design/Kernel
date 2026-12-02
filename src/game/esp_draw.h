// ============================================================
// esp_draw.h - dựng dữ liệu vẽ ESP (thuần C, không UIKit)
// ============================================================
#pragma once

#include "entity.h"
#include "skeleton.h"
#include "util/config.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    seg2_t segs[SKEL_LINK_MAX];
    int    nseg;

    v2_t   head;   bool head_ok;
    v2_t   bb_min, bb_max;   bool bb_ok;

    float  dist;
    float  hp_ratio;
    bool   visible;
    bool   dead;
    bool   is_local;
} esp_item_t;

/* trả về 1 nếu có vẽ, 0 nếu bỏ qua */
int esp_should_draw(const ent_t *e, const cfg_t *cfg, v2_t cross, float screen_h);

/* dựng 1 item; trả 0 nếu không đủ dữ liệu để vẽ */
int esp_build_item(const ent_t *e, const cfg_t *cfg, proj_fn fn, void *ctx,
                   v2_t cross, float screen_h, esp_item_t *out);

/* dựng cả pool; trả số item */
int esp_build_all(ent_pool_t *p, const cfg_t *cfg, proj_fn fn, void *ctx,
                  v2_t cross, float screen_h, esp_item_t *out, int cap);

#ifdef __cplusplus
}
#endif
