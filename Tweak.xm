// ============================================================
// Tweak.xm - entry point
//
// Thứ tự khởi động (quan trọng, đừng đảo):
//   1. anti_early()          -> tắt log, set mức stealth (chưa hook gì)
//   2. anti_install()        -> hook sysctl/fs/ptrace/... (chưa cần kernel)
//   3. kern_boot_stealth()   -> nếu có offset + libkrw/kfd: csflags, ẩn dylib
//   4. chờ game bind IL2CPP  -> features_start()
//   5. ui_init()             -> cửa sổ + nút nổi (sau khi có keyWindow)
//
// Vì sao anti trước UI: nếu bật UI trước, anti-cheat có ~200ms thấy một
// cửa sổ lạ xuất hiện trước khi ta kịp ẩn.
// ============================================================
#import <UIKit/UIKit.h>
#import <Foundation/Foundation.h>

#include "anti/anti.h"
#include "common/log.h"
#include "game/features.h"
#include "kern/boot.h"
#include "ui/ui.h"
#include "util/config.h"

/* định nghĩa trong game_loop.m (file .m -> linkage C).
   Tweak.xm biên dịch bằng Objective-C++ nên PHẢI bọc extern "C",
   nếu không tên sẽ bị mangle (__Z12game_ui_tickv) và crash lúc gọi. */
#ifdef __cplusplus
extern "C" {
#endif
extern void game_ui_tick(void);
#ifdef __cplusplus
}
#endif

static bool      g_booted = false;
static NSTimer  *g_timer  = nil;
static id        g_bgObs   = nil;
static id        g_fgObs   = nil;

static void try_boot(void);

static void on_tick(NSTimer *t) {
    (void)t;
    game_ui_tick();

    if (!g_booted) {
        try_boot();
        return;
    }
    if (!features_running() && game_bind_ready()) features_start();
}

static void begin_timers(void) {
    if (g_timer) return;

    g_timer = [NSTimer timerWithTimeInterval:0.25 repeats:YES block:^(NSTimer *t) {
        on_tick(t);
    }];
    [[NSRunLoop mainRunLoop] addTimer:g_timer forMode:NSRunLoopCommonModes];

    NSNotificationCenter *nc = [NSNotificationCenter defaultCenter];
    g_bgObs = [nc addObserverForName:UIApplicationDidEnterBackgroundNotification
                              object:nil queue:[NSOperationQueue mainQueue]
                          usingBlock:^(NSNotification *n) {
        (void)n;
        features_pause(true);
        ui_show(false);
    }];
    g_fgObs = [nc addObserverForName:UIApplicationDidBecomeActiveNotification
                              object:nil queue:[NSOperationQueue mainQueue]
                          usingBlock:^(NSNotification *n) {
        (void)n;
        features_pause(false);
    }];
}

static void try_boot(void) {
    /* chờ game có window thật (Unity tạo window sau khi load scene đầu) */
    UIWindow *kw = nil;
    for (UIWindow *w in [UIApplication sharedApplication].windows) {
        if (w.isKeyWindow) { kw = w; break; }
    }
    if (!kw || kw.bounds.size.width < 100) return;

    if (!game_bind_ready()) return;

    g_booted = true;
    LOGI("tweak: game bound -> start features");

    features_start();
    ui_init();
    ui_show(false);

    /* lần đầu: áp deep hide nếu đã bật mức 3 */
    if (g_cfg.stealth >= 3) kern_boot_stealth();
}

%ctor {
    @autoreleasepool {
        anti_early();
        anti_install();
        kern_boot_stealth();

        /* runloop chưa chạy ở đây -> đẩy sang main queue sau 0.3s */
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(0.3 * NSEC_PER_SEC)),
                       dispatch_get_main_queue(), ^{
            begin_timers();
        });
    }
}
