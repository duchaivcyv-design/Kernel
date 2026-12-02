// ============================================================
// menu_aim.m - tab "Target"
//
// Toàn bộ hàng ở đây chỉ ghi vào g_cfg; phần đọc config và áp vào game
// nằm ở aimbot.c/game_loop.m. Nhờ vậy đổi giá trị là có hiệu lực ngay
// tick sau, không cần restart.
// ============================================================
#import "menu_internal.h"
#include "util/config.h"
#include "game/aim_solver.h"
#include "game/aimbot.h"

void ui_build_aim(FFVNMenuView *v) {
    cfg_t *c = &g_cfg;

    [v addSection:@"Target"];

    [v addToggle:@"Enable" value:c->aim_on != 0 cb:^(BOOL on) {
        c->aim_on = on ? 1 : 0;
        aim_reset_state();
    }];

    [v addSeg:@"Mode" items:@[@"Legit", @"Silent"] selected:c->aim_mode cb:^(NSInteger i) {
        c->aim_mode = (int)i;
        aim_reset_state();
    }];

    [v addSeg:@"Point" items:@[@"Head", @"Neck", @"Chest", @"Spine", @"Hips", @"Near"]
        selected:c->aim_bone cb:^(NSInteger i) {
        c->aim_bone = (int)i;
    }];

    [v addSection:@"Range"];

    [v addSlider:@"Field of view" min:0 max:600 value:c->aim_fov fmt:@"%.0f px"
              cb:^(float x) { c->aim_fov = x; cfg_clamp(c); }];

    [v addToggle:@"Visible only" value:c->aim_vis_only != 0 cb:^(BOOL on) {
        c->aim_vis_only = on ? 1 : 0;
    }];

    [v addToggle:@"Same team off" value:c->aim_team_check != 0 cb:^(BOOL on) {
        c->aim_team_check = on ? 1 : 0;
    }];

    [v addSection:@"Motion"];

    [v addSlider:@"Smooth" min:1 max:20 value:c->aim_smooth fmt:@"%.1f"
              cb:^(float x) { c->aim_smooth = x; cfg_clamp(c); }];

    [v addSlider:@"Max step" min:2 max:120 value:c->aim_max_step fmt:@"%.0f px/t"
              cb:^(float x) { c->aim_max_step = x; cfg_clamp(c); }];

    [v addSlider:@"Hand shake" min:0 max:8 value:c->aim_jitter fmt:@"%.1f"
              cb:^(float x) { c->aim_jitter = x; cfg_clamp(c); }];

    [v addSlider:@"Reaction" min:0 max:400 value:c->aim_reaction_ms fmt:@"%.0f ms"
              cb:^(float x) { c->aim_reaction_ms = x; cfg_clamp(c); }];

    [v addSection:@"Prediction"];

    [v addToggle:@"Lead target" value:c->aim_pred != 0 cb:^(BOOL on) {
        c->aim_pred = on ? 1 : 0;
    }];

    [v addSlider:@"Lead factor" min:0 max:2.0 value:c->aim_lead fmt:@"%.2f"
              cb:^(float x) { c->aim_lead = x; cfg_clamp(c); }];

    [v addSlider:@"Bullet speed" min:200 max:1200 value:c->aim_bullet_speed fmt:@"%.0f m/s"
              cb:^(float x) { c->aim_bullet_speed = x; cfg_clamp(c); }];

    [v addToggle:@"Fallback bones" value:c->aim_fallback != 0 cb:^(BOOL on) {
        c->aim_fallback = on ? 1 : 0;
    }];

    [v addSection:@"Lock"];

    [v addSlider:@"Switch delay" min:0 max:800 value:c->aim_switch_ms fmt:@"%.0f ms"
              cb:^(float x) { c->aim_switch_ms = (int)x; cfg_clamp(c); }];

    [v addSlider:@"Lock FOV x" min:1.0 max:3.0 value:c->aim_lock_fov_mult fmt:@"%.2f"
              cb:^(float x) { c->aim_lock_fov_mult = x; cfg_clamp(c); }];

    [v addInfo:@"Current mode" value:[NSString stringWithUTF8String:cfg_mode_name(c->aim_mode)] live:^NSString *{
        return [NSString stringWithUTF8String:cfg_mode_name(g_cfg.aim_mode)];
    }];

    [v addInfo:@"Current point" value:[NSString stringWithUTF8String:cfg_bone_name(g_cfg.aim_bone)] live:^NSString *{
        return [NSString stringWithUTF8String:cfg_bone_name(g_cfg.aim_bone)];
    }];
}
