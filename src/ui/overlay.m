// ============================================================
// overlay.m - lớp vẽ ESP (CGContext) trên cửa sổ riêng
//
// Vẽ bằng CoreGraphics trong drawRect (không dùng Metal/GL) vì:
//   - không cần quyền truy cập GL context của game
//   - 20Hz, ~10-20 item: CPU vẫn thoải mái
//   - không tạo thêm texture/context lạ để anti-cheat soi
//
// Cửa sổ overlay: hitTest luôn nil -> không chặn touch của game.
// ============================================================
#import <UIKit/UIKit.h>
#import <QuartzCore/QuartzCore.h>

#include <string.h>
#include <math.h>
#include <pthread.h>

#include "menu_internal.h"
#include "theme.h"
#include "game/esp_draw.h"
#include "common/log.h"
#include "util/config.h"

#define OVL_MAX 64

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static esp_item_t      g_items[OVL_MAX];
static int             g_count = 0;
static bool            g_on = false;
static float           g_fov = 0;
static bool            g_fov_on = false;

@interface FFVNOverlayView : UIView
@end

@implementation FFVNOverlayView

- (instancetype)initWithFrame:(CGRect)frame {
    self = [super initWithFrame:frame];
    if (!self) return nil;
    self.backgroundColor = [UIColor clearColor];
    self.userInteractionEnabled = NO;
    self.opaque = NO;
    self.clearsContextBeforeDrawing = YES;
    return self;
}

- (void)drawRect:(CGRect)rect {
    CGContextRef ctx = UIGraphicsGetCurrentContext();
    if (!ctx) return;

    esp_item_t local[OVL_MAX];
    int n = 0;

    pthread_mutex_lock(&g_lock);
    n = g_count;
    if (n > OVL_MAX) n = OVL_MAX;
    memcpy(local, g_items, sizeof(esp_item_t) * (size_t)n);
    bool on = g_on;
    float fov = g_fov;
    bool fov_on = g_fov_on;
    pthread_mutex_unlock(&g_lock);

    if (!on) return;

    CGSize s = self.bounds.size;

    /* ---- FOV vòng tròn ---- */
    if (fov_on && fov > 4) {
        CGContextSetStrokeColorWithColor(ctx, [[UIColor colorWithWhite:1.0 alpha:0.18] CGColor]);
        CGContextSetLineWidth(ctx, 1.0);
        CGContextStrokeEllipseInRect(ctx, CGRectMake(s.width / 2 - fov, s.height / 2 - fov,
                                                     fov * 2, fov * 2));
        /* chấm tâm */
        CGContextSetFillColorWithColor(ctx, [[UIColor colorWithWhite:1.0 alpha:0.35] CGColor]);
        CGContextFillEllipseInRect(ctx, CGRectMake(s.width / 2 - 1.5, s.height / 2 - 1.5, 3, 3));
    }

    CGFloat thick = MAX(0.8, g_cfg.esp_thick);
    CGContextSetLineWidth(ctx, thick);
    CGContextSetLineCap(ctx, kCGLineCapRound);

    for (int i = 0; i < n; i++) {
        esp_item_t *it = &local[i];
        if (it->is_local) continue;

        UIColor *col = it->visible
            ? [UIColor colorWithRed:0.20 green:0.90 blue:0.55 alpha:0.95]
            : [UIColor colorWithRed:0.95 green:0.55 blue:0.20 alpha:0.85];
        if (it->hp_ratio > 0 && it->hp_ratio < 0.35)
            col = [UIColor colorWithRed:1.0 green:0.25 blue:0.25 alpha:0.95];

        CGContextSetStrokeColorWithColor(ctx, col.CGColor);
        CGContextSetFillColorWithColor(ctx, col.CGColor);

        /* ---- skeleton ---- */
        for (int k = 0; k < it->nseg; k++) {
            CGContextMoveToPoint(ctx, it->segs[k].a.x, it->segs[k].a.y);
            CGContextAddLineToPoint(ctx, it->segs[k].b.x, it->segs[k].b.y);
            CGContextStrokePath(ctx);
        }

        /* ---- box ---- */
        if (it->bb_ok) {
            CGRect r = CGRectMake(it->bb_min.x, it->bb_min.y,
                                  it->bb_max.x - it->bb_min.x,
                                  it->bb_max.y - it->bb_min.y);
            if (r.size.width > 4 && r.size.height > 6) {
                CGContextSetLineWidth(ctx, thick * 0.9f);
                CGContextStrokeRect(ctx, r);

                /* ---- health bar (trái box) ---- */
                if (it->hp_ratio >= 0) {
                    CGFloat hbw = 2.5, gap = 3;
                    CGFloat x = r.origin.x - gap - hbw;
                    CGFloat h = r.size.height;
                    CGContextSetFillColorWithColor(ctx, [[UIColor colorWithWhite:0 alpha:0.55] CGColor]);
                    CGContextFillRect(ctx, CGRectMake(x, r.origin.y, hbw, h));
                    CGFloat hpH = h * MAX(0.0, MIN(1.0, it->hp_ratio));
                    CGContextSetFillColorWithColor(ctx, col.CGColor);
                    CGContextFillRect(ctx, CGRectMake(x, r.origin.y + (h - hpH), hbw, hpH));
                }
            }
        }

        /* ---- head dot ---- */
        if (it->head_ok) {
            CGContextFillEllipseInRect(ctx, CGRectMake(it->head.x - 2.2, it->head.y - 2.2, 4.4, 4.4));
        }

        /* ---- line từ tâm dưới ---- */
        if (g_cfg.esp_line) {
            CGContextSetLineWidth(ctx, thick * 0.5f);
            CGContextSetStrokeColorWithColor(ctx, [col colorWithAlphaComponent:0.35].CGColor);
            CGContextMoveToPoint(ctx, s.width / 2, s.height - 10);
            CGContextAddLineToPoint(ctx, it->bb_ok ? it->bb_min.x + (it->bb_max.x - it->bb_min.x) / 2
                                                   : it->head.x,
                                    it->bb_ok ? it->bb_max.y : it->head.y);
            CGContextStrokePath(ctx);
            CGContextSetLineWidth(ctx, thick);
        }

        /* ---- text: tên + khoảng cách ---- */
        if (g_cfg.esp_name || g_cfg.esp_dist) {
            NSMutableString *txt = [NSMutableString string];
            if (g_cfg.esp_name) [txt appendFormat:@"#%u", it->dist > 0 ? 0u : 0u];
            if (g_cfg.esp_dist) [txt appendFormat:@"%.0fm", it->dist];
            if (txt.length == 0) [txt appendString:@" "];

            UIFont *f = [UIFont monospacedSystemFontOfSize:9.5 weight:UIFontWeightSemibold];
            NSDictionary *attrs = @{ NSFontAttributeName: f, NSForegroundColorAttributeName: col };
            CGFloat y = it->bb_ok ? it->bb_min.y - 12 : it->head.y - 14;
            [txt drawAtPoint:CGPointMake(it->head.x - 10, y) withAttributes:attrs];
        }
    }
}

@end

/* ---------- window ---------- */
@interface FFVNOverlayWindow : UIWindow
@end
@implementation FFVNOverlayWindow
- (UIView *)hitTest:(CGPoint)point withEvent:(UIEvent *)event { return nil; }
- (BOOL)pointInside:(CGPoint)point withEvent:(UIEvent *)event { return NO; }
@end

static FFVNOverlayWindow *g_win = nil;
static FFVNOverlayView   *g_view = nil;

bool overlay_init(void) {
    if (g_win) return true;
    CGRect b = [UIScreen mainScreen].bounds;
    g_win = [[FFVNOverlayWindow alloc] initWithFrame:b];
    g_win.windowLevel = UIWindowLevelStatusBar + 5;
    g_win.backgroundColor = [UIColor clearColor];
    g_win.rootViewController = [[UIViewController alloc] init];
    g_win.rootViewController.view.backgroundColor = [UIColor clearColor];
    g_view = [[FFVNOverlayView alloc] initWithFrame:g_win.bounds];
    [g_win.rootViewController.view addSubview:g_view];
    [g_win setHidden:NO];
    LOGI("overlay: init ok");
    return true;
}

void overlay_set_enabled(bool on) {
    if (!g_win) overlay_init();
    g_on = on;
    if (!on) {
        pthread_mutex_lock(&g_lock);
        g_count = 0;
        pthread_mutex_unlock(&g_lock);
        [g_view setNeedsDisplay];
    }
}

bool overlay_enabled(void) { return g_on; }

void overlay_push_items(void *items, int count) {
    if (!items || count <= 0) {
        pthread_mutex_lock(&g_lock);
        g_count = 0;
        pthread_mutex_unlock(&g_lock);
        return;
    }
    if (count > OVL_MAX) count = OVL_MAX;
    pthread_mutex_lock(&g_lock);
    memcpy(g_items, items, sizeof(esp_item_t) * (size_t)count);
    g_count = count;
    pthread_mutex_unlock(&g_lock);
}

void overlay_set_fov(float radius, bool on) {
    g_fov = radius;
    g_fov_on = on;
}

void overlay_refresh(void) {
    if (!g_view) return;
    dispatch_async(dispatch_get_main_queue(), ^{
        [g_view setNeedsDisplay];
    });
}
