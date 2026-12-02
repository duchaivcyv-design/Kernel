// ============================================================
// touch.m - thực thi quỹ đạo touch
//
// Không dùng UIView touch: UIKit đánh dấu synthetic event và yêu cầu
// main thread. Ở đây đi thẳng IOHID (hid_event.m) + quỹ đạo từ touch_path.c.
//
// Chống chồng: chỉ 1 drag tại 1 thời điểm; drag mới sẽ huỷ drag cũ
// (giống người: không thể kéo 2 hướng cùng lúc).
// ============================================================
#import <Foundation/Foundation.h>
#include <stdatomic.h>
#include <unistd.h>
#include <stdlib.h>

#include "touch.h"
#include "hid_event.h"
#include "touch_path.h"
#include "../common/log.h"

static dispatch_queue_t g_q = NULL;
static _Atomic(int)     g_busy = 0;
static _Atomic(int)     g_cancel = 0;
static bool             g_inited = false;

bool touch_ok(void) { return g_inited && hid_ready(); }

bool touch_init(void) {
    if (g_inited) return true;
    if (!hid_init()) {
        LOGE("touch: hid_init fail");
        return false;
    }
    g_q = dispatch_queue_create("com.apple.uikit.eventfetch-thread", NULL);
    g_inited = true;
    LOGI("touch: ready");
    return true;
}

void touch_set_screen(float w, float h) { hid_set_screen_size(w, h); }

void touch_down(v2_t p) { hid_begin(p); }
void touch_move(v2_t p) { hid_move(p); }
void touch_up(v2_t p)   { hid_end(p); }

void touch_tap(v2_t p, float hold_ms) {
    if (!g_inited && !touch_init()) return;
    hid_tap(p, hold_ms);
}

bool touch_drag_busy(void) { return atomic_load(&g_busy) != 0; }

void touch_drag_cancel(void) { atomic_store(&g_cancel, 1); }

static void run_path(touch_path_t *path) {
    if (!path || path->n < 2) return;

    hid_begin(path->pts[0].p);

    float last_t = 0.0f;
    for (int i = 1; i < path->n; i++) {
        if (atomic_load(&g_cancel)) break;

        float dt = path->pts[i].t - last_t;
        last_t = path->pts[i].t;
        if (dt > 0.001f) usleep((useconds_t)(dt * 1000000.0f));
        else             usleep(1000);

        hid_move(path->pts[i].p);
    }

    hid_end(path->pts[path->n - 1].p);
}

bool touch_drag_cfg(v2_t from, v2_t delta, float duration_ms, uint32_t seed,
                    float curvature, float jitter, float overshoot) {
    if (!g_inited && !touch_init()) return false;
    if (touch_drag_busy()) {
        /* huỷ drag cũ rồi nhận drag mới: aim đổi target liên tục là bình thường */
        touch_drag_cancel();
        usleep(2000);
    }

    touch_path_cfg_t cfg;
    touch_path_defaults(&cfg);
    cfg.curvature = curvature;
    cfg.jitter    = jitter;
    cfg.overshoot = overshoot;
    /* thời gian ngắn -> ít điểm; dài -> nhiều điểm */
    int pts = (int)(duration_ms / 8.0f);
    if (pts < 8)  pts = 8;
    if (pts > 32) pts = 32;
    cfg.points = pts;

    touch_path_t *path = malloc(sizeof(touch_path_t));
    if (!path) return false;

    touch_path_build_delta(path, from, delta, duration_ms / 1000.0f, seed, &cfg);

    atomic_store(&g_busy, 1);
    atomic_store(&g_cancel, 0);

    dispatch_async(g_q, ^{
        run_path(path);
        free(path);
        atomic_store(&g_busy, 0);
    });
    return true;
}

bool touch_drag(v2_t from, v2_t delta, float duration_ms, uint32_t seed) {
    return touch_drag_cfg(from, delta, duration_ms, seed, 0.12f, 1.4f, 0.05f);
}
