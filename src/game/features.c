// ============================================================
// features.c - scheduler
//
// Nhịp:
//   refresh entity : 90 Hz  (xương anim đổi mỗi frame -> cần cao)
//   aim tick       : 90 Hz  (kéo tâm 1 lần / ~11ms)
//   esp render     : 20 Hz  (vẽ lại canvas)
//   Đo fps để hiển thị trong menu
// ============================================================
#include "features.h"
#include "common/timing.h"
#include "common/log.h"
#include "util/vecmath.h"

#include <pthread.h>
#include <unistd.h>

static pthread_t        g_thread;
static volatile int     g_stop = 0;
static volatile int     g_started = 0;
static features_stats_t g_stats;

#define HZ_REFRESH 90.0
#define HZ_AIM     90.0
#define HZ_RENDER  20.0

void features_defaults(void) {
    cfg_defaults(&g_cfg);
    cfg_clamp(&g_cfg);
}

bool features_running(void) { return g_stats.running; }
bool features_paused(void)  { return g_stats.paused; }

void features_pause(bool on) { g_stats.paused = on; }

const features_stats_t *features_stats(void) { return &g_stats; }

void features_tick(void) {
    if (!g_stats.running) {
        g_stats.running = true;
        g_stats.ticks = 0;
    }

    uint64_t frame = ffvn_frame_tick();
    float dt = ffvn_dt();
    g_stats.ticks++;

    if (g_stats.paused) return;

    /* ---------- 1. đọc game ---------- */
    static double t_refresh = 0.0;
    double now = ffvn_now_s();
    if (now - t_refresh >= 1.0 / HZ_REFRESH) {
        t_refresh = now;
        if (game_bind_ready()) game_refresh();
        g_stats.ents = (uint32_t)g_pool.count;
        g_stats.frames++;
    }

    /* ---------- 2. aim ---------- */
    static double t_aim = 0.0;
    if (now - t_aim >= 1.0 / HZ_AIM) {
        t_aim = now;
        if (g_cfg.aim_on && game_bind_ready()) {
            game_aim_tick();
            g_stats.aim_ticks++;
        }
    }

    /* ---------- 3. esp ---------- */
    static double t_render = 0.0;
    if ((now - t_render >= 1.0 / HZ_RENDER) && g_cfg.esp_on) {
        t_render = now;
        game_esp_render();
    }

    /* ---------- 4. đo fps ---------- */
    static uint64_t last = 0;
    static double   last_t = 0.0;
    if (now - last_t > 1.0) {
        uint64_t d = g_stats.ticks - last;
        g_stats.tick_hz = (float)(d / (now - last_t));
        last = g_stats.ticks;
        last_t = now;
    }

    (void)frame;
    (void)dt;
}

static void *feature_loop(void *arg) {
    (void)arg;

    /* chờ game bind xong (tối đa ~3 phút) */
    for (int i = 0; i < 1800 && !g_stop; i++) {
        if (game_bind_ready()) break;
        usleep(100 * 1000);
    }

    if (g_stop) return NULL;

    game_config_load();
    LOGI("loop start");

    const double target = 1.0 / 240.0;   /* tick 240Hz, việc thật chia theo HZ_* */

    while (!g_stop) {
        double t0 = ffvn_now_s();
        features_tick();

        double spent = ffvn_now_s() - t0;
        double sleep_s = target - spent;
        if (sleep_s < 0.0005) sleep_s = 0.0005;
        usleep((useconds_t)(sleep_s * 1e6));
    }

    g_stats.running = false;
    LOGI("loop stop");
    return NULL;
}

void features_start(void) {
    if (g_started) return;
    g_started = 1;
    g_stop = 0;

    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
    /* stack nhỏ: dễ bị scan thấy stack lớn bất thường */
    pthread_attr_setstacksize(&attr, 512 * 1024);

    if (pthread_create(&g_thread, &attr, feature_loop, NULL) != 0) {
        LOGE("pthread_create failed");
        g_started = 0;
    }
    pthread_attr_destroy(&attr);
}

void features_stop(void) {
    g_stop = 1;
    g_started = 0;
    game_config_save();
    g_stats.running = false;
}
