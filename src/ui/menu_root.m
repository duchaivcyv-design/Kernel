// ============================================================
// menu_root.m - cửa sổ nổi, nút mở menu, toast, C API ui_*
//
// Cửa sổ riêng (UIWindow) đặt trên keyWindow với windowLevel cao,
// không nhận touch ngoài vùng menu (hitTest trả nil cho phần trong suốt).
// ============================================================
#import "menu_internal.h"
#import "ui.h"
#import "theme.h"

#include <stdio.h>

#include "util/config.h"
#include "game/features.h"
#include "game/aimbot.h"
#include "common/log.h"
#include "anti/anti.h"

/* ---------- window cho phép touch xuyên qua phần trong suốt ---------- */
@interface FFVNPassWindow : UIWindow
@end
@implementation FFVNPassWindow
- (UIView *)hitTest:(CGPoint)point withEvent:(UIEvent *)event {
    UIView *v = [super hitTest:point withEvent:event];
    if (v == self) return nil;
    return v;
}
@end

/* ---------- root view: chứa nút nổi + panel ---------- */
@interface FFVNRootView : UIView
@property (nonatomic, strong) UIButton *floatBtn;
@property (nonatomic, strong) UILabel  *toast;
@property (nonatomic, strong) FFVNMenuView *menu;
@property (nonatomic, strong) NSTimer  *autoHide;
@property (nonatomic, assign) CGPoint   lastCenter;
@end

@implementation FFVNRootView

- (instancetype)initWithFrame:(CGRect)frame {
    self = [super initWithFrame:frame];
    if (!self) return nil;
    self.backgroundColor = [UIColor clearColor];

    _floatBtn = [UIButton buttonWithType:UIButtonTypeCustom];
    _floatBtn.frame = CGRectMake(frame.size.width - 56, 120, 40, 40);
    _floatBtn.layer.cornerRadius = 20;
    _floatBtn.backgroundColor = [th_bg() colorWithAlphaComponent:0.65];
    _floatBtn.layer.borderWidth = 0.6;
    _floatBtn.layer.borderColor = [th_accent() colorWithAlphaComponent:0.6].CGColor;
    _floatBtn.titleLabel.font = [UIFont systemFontOfSize:13 weight:UIFontWeightBold];
    [_floatBtn setTitle:@"•••" forState:UIControlStateNormal];
    [_floatBtn setTitleColor:[th_accent() colorWithAlphaComponent:0.9] forState:UIControlStateNormal];
    [_floatBtn addTarget:self action:@selector(toggleMenu) forControlEvents:UIControlEventTouchUpInside];

    UIPanGestureRecognizer *pan = [[UIPanGestureRecognizer alloc] initWithTarget:self action:@selector(floatPanned:)];
    [_floatBtn addGestureRecognizer:pan];

    [self addSubview:_floatBtn];

    _toast = [[UILabel alloc] initWithFrame:CGRectMake(0, 0, 220, 32)];
    _toast.center = CGPointMake(frame.size.width / 2, frame.size.height - 90);
    _toast.backgroundColor = [[UIColor blackColor] colorWithAlphaComponent:0.75];
    _toast.textColor = [UIColor whiteColor];
    _toast.font = th_font_small();
    _toast.textAlignment = NSTextAlignmentCenter;
    _toast.layer.cornerRadius = 10;
    _toast.layer.masksToBounds = YES;
    _toast.alpha = 0;
    [self addSubview:_toast];

    return self;
}

- (void)toggleMenu { ui_toggle(); }

- (void)floatPanned:(UIPanGestureRecognizer *)g {
    CGPoint d = [g translationInView:self];
    CGPoint c = CGPointMake(_floatBtn.center.x + d.x, _floatBtn.center.y + d.y);
    c.x = MAX(28, MIN(self.bounds.size.width - 28, c.x));
    c.y = MAX(60, MIN(self.bounds.size.height - 40, c.y));
    _floatBtn.center = c;
    [g setTranslation:CGPointZero inView:self];

    if (g.state == UIGestureRecognizerStateEnded) {
        /* dính cạnh cho gọn */
        CGFloat targetX = (c.x < self.bounds.size.width / 2) ? 28 : self.bounds.size.width - 28;
        [UIView animateWithDuration:0.18 animations:^{
            self.floatBtn.center = CGPointMake(targetX, c.y);
        }];
    }
}

- (void)showToast:(NSString *)text {
    _toast.text = text;
    _toast.alpha = 0;
    [UIView animateWithDuration:0.15 animations:^{ self.toast.alpha = 1.0; }
                     completion:^(BOOL f) {
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(1.4 * NSEC_PER_SEC)),
                       dispatch_get_main_queue(), ^{
            [UIView animateWithDuration:0.25 animations:^{ self.toast.alpha = 0.0; }];
        });
    }];
}

@end

#pragma mark - manager

static FFVNPassWindow *g_win = nil;
static FFVNRootView   *g_root = nil;
static FFVNMenuView   *g_menu = nil;
static bool            g_visible = false;

static CGSize screen_size(void) {
    CGRect b = [UIScreen mainScreen].bounds;
    return b.size;
}

static void layout_menu(void) {
    CGSize s = screen_size();
    CGFloat w = MIN(330.0, s.width - 24);
    CGFloat h = MIN(470.0, s.height - 120);
    if (!g_menu) {
        g_menu = [[FFVNMenuView alloc] initWithFrame:CGRectMake(0, 0, w, h)];
        g_menu.center = CGPointMake(s.width / 2, s.height / 2);
        g_menu.layer.shadowColor = [UIColor blackColor].CGColor;
        g_menu.layer.shadowOpacity = 0.35;
        g_menu.layer.shadowRadius = 18;
        g_menu.layer.shadowOffset = CGSizeMake(0, 6);
        [g_root addSubview:g_menu];
    }
    /* khôi phục vị trí đã lưu */
    if (g_cfg.menu_x > 0 && g_cfg.menu_y > 0) {
        g_menu.center = CGPointMake(g_cfg.menu_x, g_cfg.menu_y);
    }
}

bool ui_init(void) {
    if (g_win) return true;

    CGSize s = screen_size();
    g_win = [[FFVNPassWindow alloc] initWithFrame:CGRectMake(0, 0, s.width, s.height)];
    g_win.windowLevel = UIWindowLevelAlert + 10;
    g_win.backgroundColor = [UIColor clearColor];
    g_win.rootViewController = [[UIViewController alloc] init];
    g_win.rootViewController.view.backgroundColor = [UIColor clearColor];

    g_root = [[FFVNRootView alloc] initWithFrame:g_win.bounds];
    [g_win.rootViewController.view addSubview:g_root];
    [g_win setHidden:NO];

    layout_menu();
    g_menu.hidden = YES;

    overlay_init();
    th_set_style(g_cfg.menu_style);

    LOGI("ui: init ok (%.0fx%.0f)", s.width, s.height);
    return true;
}

void ui_show(bool on) {
    if (!g_win && !ui_init()) return;
    if (on == g_visible) return;
    g_visible = on;

    if (on) {
        g_menu.hidden = NO;
        g_menu.alpha = 0;
        g_menu.transform = CGAffineTransformMakeScale(0.92, 0.92);
        [UIView animateWithDuration:0.18 animations:^{
            g_menu.alpha = 1;
            g_menu.transform = CGAffineTransformIdentity;
        }];
        [g_root bringSubviewToFront:g_menu];
        [g_root bringSubviewToFront:g_root.floatBtn];
        anti_on_menu_open();
        ui_reload();
    } else {
        [UIView animateWithDuration:0.14 animations:^{ g_menu.alpha = 0; }
                         completion:^(BOOL f) {
            g_menu.hidden = YES;
            g_cfg.menu_x = g_menu.center.x;
            g_cfg.menu_y = g_menu.center.y;
            game_config_save();
        }];
        anti_on_menu_close();
    }
}

void ui_toggle(void) { ui_show(!g_visible); }

bool ui_visible(void) { return g_visible; }

void ui_reload(void) {
    if (!g_menu) return;
    th_set_style(g_cfg.menu_style);
    [g_menu reload];
}

void ui_set_status(const char *text) {
    if (!g_menu || !text) return;
    [g_menu setStatus:[NSString stringWithUTF8String:text]];
}

void ui_toast(const char *text) {
    if (!text || !g_root) return;
    [g_root showToast:[NSString stringWithUTF8String:text]];
}

float ui_screen_w(void) { return (float)screen_size().width; }
float ui_screen_h(void) { return (float)screen_size().height; }

void ui_tick(void) {
    if (!g_menu || !g_visible) return;

    const features_stats_t *fs = features_stats();
    char buf[128];
    snprintf(buf, sizeof(buf), "%s | %u ent | %.0f fps | t%llu",
             game_bind_ready() ? "ready" : "binding",
             fs ? fs->ents : 0,
             fs ? fs->tick_hz : 0.0f,
             (unsigned long long)(fs ? fs->ticks : 0));
    [g_menu setStatus:[NSString stringWithUTF8String:buf]];
    [g_menu bumpLive];
}
