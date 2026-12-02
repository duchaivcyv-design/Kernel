// ============================================================
// menu_misc.m - tab "World" (weapon/move/camera) + tab "Hidden" (stealth)
// ============================================================
#import "menu_internal.h"
#include "util/config.h"
#include "game/features.h"
#include "game/weapon.h"
#include "anti/anti.h"
#include "kern/boot.h"
#include "kern/kern.h"
#include "kern/koff.h"
#include "kern/hide.h"
#include "ui.h"

void ui_build_misc(FFVNMenuView *v) {
    cfg_t *c = &g_cfg;

    [v addSection:@"Weapon"];
    [v addToggle:@"No recoil" value:c->no_recoil != 0 cb:^(BOOL on) { c->no_recoil = on ? 1 : 0; }];
    [v addToggle:@"No spread" value:c->no_spread != 0 cb:^(BOOL on) { c->no_spread = on ? 1 : 0; }];
    [v addToggle:@"Fast fire" value:c->fast_fire != 0 cb:^(BOOL on) { c->fast_fire = on ? 1 : 0; }];
    [v addToggle:@"No reload" value:c->no_reload != 0 cb:^(BOOL on) { c->no_reload = on ? 1 : 0; }];
    [v addToggle:@"Ammo hold" value:c->inf_ammo != 0 cb:^(BOOL on) { c->inf_ammo = on ? 1 : 0; }];
    [v addSlider:@"Fire rate x" min:1.0 max:3.0 value:c->fire_rate_mult fmt:@"%.2f"
              cb:^(float x) { c->fire_rate_mult = x; cfg_clamp(c); }];

    [v addSection:@"Movement"];
    [v addToggle:@"Speed" value:c->speed_on != 0 cb:^(BOOL on) { c->speed_on = on ? 1 : 0; }];
    [v addSlider:@"Speed x" min:1.0 max:2.0 value:c->speed_mul fmt:@"%.2f"
              cb:^(float x) { c->speed_mul = x; cfg_clamp(c); }];
    [v addSlider:@"Jump x" min:1.0 max:2.0 value:c->jump_mul fmt:@"%.2f"
              cb:^(float x) { c->jump_mul = x; cfg_clamp(c); }];

    [v addSection:@"Camera"];
    [v addToggle:@"Field of view" value:c->cam_fov_on != 0 cb:^(BOOL on) { c->cam_fov_on = on ? 1 : 0; }];
    [v addSlider:@"FOV value" min:60 max:140 value:c->cam_fov fmt:@"%.0f"
              cb:^(float x) { c->cam_fov = x; cfg_clamp(c); }];
    [v addToggle:@"Unlock FPS" value:c->unlock_fps != 0 cb:^(BOOL on) { c->unlock_fps = on ? 1 : 0; }];
    [v addToggle:@"Antenna" value:c->antenna != 0 cb:^(BOOL on) { c->antenna = on ? 1 : 0; }];

    [v addSection:@"Config"];
    [v addButton:@"Save settings" danger:NO cb:^{
        game_config_save();
        ui_toast("Saved");
    }];
    [v addButton:@"Reset to defaults" danger:YES cb:^{
        cfg_defaults(&g_cfg);
        cfg_clamp(&g_cfg);
        game_config_save();
        ui_reload();
        ui_toast("Defaults restored");
    }];

    [v addInfo:@"Weapon patch" value:@"-" live:^NSString *{
        return weapon_any_on(&g_cfg) ? @"active" : @"off";
    }];
}

void ui_build_stealth(FFVNMenuView *v) {
    cfg_t *c = &g_cfg;

    [v addSection:@"Visibility"];
    [v addSeg:@"Level" items:@[@"Off", @"Basic", @"Strong", @"Deep"]
        selected:c->stealth cb:^(NSInteger i) {
        c->stealth = (int)i;
        anti_set_level((int)i);
        anti_install();
    }];

    [v addToggle:@"Wipe strings" value:c->hide_strings != 0 cb:^(BOOL on) {
        c->hide_strings = on ? 1 : 0;
    }];
    [v addToggle:@"Wipe on close" value:c->wipe_on_close != 0 cb:^(BOOL on) {
        c->wipe_on_close = on ? 1 : 0;
    }];
    [v addToggle:@"Hide when closed" value:c->hide_menu_when_closed != 0 cb:^(BOOL on) {
        c->hide_menu_when_closed = on ? 1 : 0;
    }];

    [v addSection:@"Kernel"];

    [v addInfo:@"Backend" value:@"-" live:^NSString *{
        return [NSString stringWithUTF8String:kern_backend_name()];
    }];
    [v addInfo:@"Base" value:@"-" live:^NSString *{
        uint64_t b = kern_base();
        return b ? [NSString stringWithFormat:@"%#llx", b] : @"none";
    }];
    [v addInfo:@"Offsets" value:@"-" live:^NSString *{
        return koff_verified() ? @"verified" : @"not loaded";
    }];
    [v addInfo:@"Reads / writes" value:@"-" live:^NSString *{
        const kern_stats_t *s = kern_stats();
        return [NSString stringWithFormat:@"%llu / %llu",
                (unsigned long long)s->reads, (unsigned long long)s->writes];
    }];
    [v addInfo:@"Hidden images" value:@"-" live:^NSString *{
        return [NSString stringWithFormat:@"%d", (int)hide_stats()->images_hidden];
    }];

    [v addButton:@"Apply deep hide" danger:NO cb:^{
        int n = kern_boot_stealth();
        ui_toast(n > 0 ? "Deep hide applied" : "Kernel layer not available");
    }];

    [v addButton:@"Unload hooks" danger:YES cb:^{
        anti_shutdown();
        kern_stealth_stop();
        ui_toast("Hooks removed");
    }];

    [v addSection:@"Status"];
    [v addInfo:@"Hooks" value:@"-" live:^NSString *{
        return [NSString stringWithFormat:@"%d", anti_stats()->hooks];
    }];
    [v addInfo:@"Anti level" value:@"-" live:^NSString *{
        return [NSString stringWithFormat:@"%d", anti_stats()->level];
    }];
    [v addInfo:@"Exposure" value:@"-" live:^NSString *{
        int s = anti_stats()->last_score;
        return [NSString stringWithFormat:@"%d%%", s < 0 ? 0 : s];
    }];
    [v addInfo:@"Uptime ticks" value:@"-" live:^NSString *{
        return [NSString stringWithFormat:@"%llu", (unsigned long long)anti_stats()->ticks];
    }];
}
