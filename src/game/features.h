// ============================================================
// features.h - vòng lặp chính (thuần C, dùng pthread)
//
// iOS layer cung cấp 4 hàm impl (định nghĩa trong *.m):
//   game_bind_ready()   -> 1 khi il2cpp đã bind xong
//   game_refresh()      -> đọc entity + xương vào g_pool
//   game_aim_tick()     -> chọn target + kéo tâm
//   game_esp_render()   -> setNeedsDisplay canvas
//   game_config_io()    -> lưu/đọc config (NSUserDefaults)
// ============================================================
#pragma once

#include "common/types.h"
#include "entity.h"
#include "util/config.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ---- iOS layer phải định nghĩa ---- */
int  game_bind_ready(void);
void game_refresh(void);
void game_aim_tick(void);
void game_esp_render(void);
void game_config_load(void);
void game_config_save(void);

typedef struct {
    uint64_t ticks;
    uint64_t aim_ticks;
    uint64_t frames;
    uint32_t ents;
    float    fps;
    float    tick_hz;
    bool     running;
    bool     paused;
} features_stats_t;

void  features_start(void);
void  features_stop(void);
void  features_pause(bool on);
bool  features_paused(void);
bool  features_running(void);

void  features_defaults(void);
const features_stats_t *features_stats(void);

/* gọi trực tiếp khi test / khi không muốn tạo thread */
void  features_tick(void);

#ifdef __cplusplus
}
#endif
