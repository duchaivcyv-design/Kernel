// ============================================================
// esp.m - nối bone state -> esp_item_t -> overlay
//
// Điểm chính:
//   - Vị trí xương đọc từ bone state (đã anim theo frame) chứ không dùng
//     toạ độ tĩnh của entity -> box/skeleton bám đúng khi target chạy/nhảy.
//   - Chiếu qua camera cache (camera.c) thay vì WorldToScreenPoint từng xương.
//   - Khi bật "All limbs" vẽ cả tay/chân; tắt thì chỉ cột sống + đầu.
// ============================================================
#import <Foundation/Foundation.h>

#include "esp.h"
#include "esp_draw.h"
#include "camera.h"
#include "entity.h"
#include "skeleton.h"
#include "common/log.h"
#include "util/config.h"
#include "../ui/menu_internal.h"
#include "../ui/ui.h"

static int  g_count = 0;
static int  g_bones = 0;
static bool g_proj_ok = false;

int  esp_last_count(void)    { return g_count; }
int  esp_last_bones(void)    { return g_bones; }
bool esp_projection_ok(void) { return g_proj_ok; }

/* callback chiếu cho skeleton.c/esp_draw.c */
static int proj_cb(void *ctx, v3_t world, v2_t *out) {
    (void)ctx;
    return camera_w2s(world, out) ? 1 : 0;
}

bool esp_init(void) {
    if (!camera_init()) {
        LOGE("esp: camera chua san sang");
        return false;
    }
    LOGI("esp: init ok");
    return true;
}

void esp_frame(void) {
    if (!g_cfg.esp_on) {
        g_count = 0;
        overlay_set_enabled(false);
        return;
    }
    overlay_set_enabled(true);

    if (!camera_ready() && !camera_init()) return;
    camera_tick();

    v2_t cross = { ui_screen_w() * 0.5f, ui_screen_h() * 0.5f };

    static esp_item_t items[ENT_MAX];
    int n = 0;
    int bones = 0;

    for (int i = 0; i < g_pool.count && i < ENT_MAX; i++) {
        ent_t *e = &g_pool.items[i];
        if (!e->obj) continue;
        if (e->is_local) continue;
        if (e->dead) continue;

        if (e->bones_ok) bones += bone_resolved_count(&e->bones);

        esp_item_t it;
        if (!esp_build_item(e, &g_cfg, proj_cb, NULL, cross, ui_screen_h(), &it))
            continue;
        if (it.is_local) continue;

        items[n++] = it;
    }

    g_count = n;
    g_bones = bones;
    g_proj_ok = camera_cached();

    overlay_push_items(items, n);
    overlay_set_fov(g_cfg.aim_fov, g_cfg.aim_on != 0);
    overlay_refresh();
}
