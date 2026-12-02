// ============================================================
// menu_esp.m - tab "Visual"
// ============================================================
#import "menu_internal.h"
#include "util/config.h"
#include "game/esp.h"

void ui_build_esp(FFVNMenuView *v) {
    cfg_t *c = &g_cfg;

    [v addSection:@"Overlay"];

    [v addToggle:@"Enable" value:c->esp_on != 0 cb:^(BOOL on) {
        c->esp_on = on ? 1 : 0;
        overlay_set_enabled(on);
    }];

    [v addToggle:@"Box" value:c->esp_box != 0 cb:^(BOOL on) { c->esp_box = on ? 1 : 0; }];
    [v addToggle:@"Skeleton" value:c->esp_skel != 0 cb:^(BOOL on) { c->esp_skel = on ? 1 : 0; }];
    [v addToggle:@"All limbs" value:c->esp_skel_all != 0 cb:^(BOOL on) { c->esp_skel_all = on ? 1 : 0; }];
    [v addToggle:@"Head dot" value:c->esp_head_dot != 0 cb:^(BOOL on) { c->esp_head_dot = on ? 1 : 0; }];
    [v addToggle:@"Name" value:c->esp_name != 0 cb:^(BOOL on) { c->esp_name = on ? 1 : 0; }];
    [v addToggle:@"Health" value:c->esp_hp != 0 cb:^(BOOL on) { c->esp_hp = on ? 1 : 0; }];
    [v addToggle:@"Distance" value:c->esp_dist != 0 cb:^(BOOL on) { c->esp_dist = on ? 1 : 0; }];
    [v addToggle:@"Line" value:c->esp_line != 0 cb:^(BOOL on) { c->esp_line = on ? 1 : 0; }];

    [v addSection:@"Filter"];

    [v addToggle:@"Same team off" value:c->esp_team_check != 0 cb:^(BOOL on) {
        c->esp_team_check = on ? 1 : 0;
    }];

    [v addSlider:@"Range" min:20 max:500 value:c->esp_max_dist fmt:@"%.0f m"
              cb:^(float x) { c->esp_max_dist = x; cfg_clamp(c); }];

    [v addSlider:@"Line width" min:0.5 max:4.0 value:c->esp_thick fmt:@"%.1f"
              cb:^(float x) { c->esp_thick = x; cfg_clamp(c); }];

    [v addSection:@"Animation"];

    [v addToggle:@"Follow anim" value:c->esp_bone_anim != 0 cb:^(BOOL on) {
        c->esp_bone_anim = on ? 1 : 0;
    }];

    [v addInfo:@"Draw list" value:@"0" live:^NSString *{
        return [NSString stringWithFormat:@"%d", esp_last_count()];
    }];

    [v addInfo:@"Bones/frame" value:@"0" live:^NSString *{
        return [NSString stringWithFormat:@"%d", esp_last_bones()];
    }];

    [v addInfo:@"Projection" value:@"-" live:^NSString *{
        return esp_projection_ok() ? @"cached" : @"slow";
    }];
}
