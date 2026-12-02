// ============================================================
// menu.m - cửa sổ menu + nút nổi + khung panel
//
// Đặc điểm chống "nhận diện menu":
//   - Không dùng UIAlertController / UITableView mặc định trông lạ
//   - Panel tự vẽ, bo góc, shadow mờ, không có tiêu đề kiểu "Mod Menu"
//   - Nút nổi nhỏ, trong suốt, kéo được, tự ẩn sau 4s không chạm
//   - Toàn bộ chữ trong menu dùng tiếng Anh trung tính ("Target", "Smooth")
//     không dùng từ khoá bị quét ("aimbot", "wallhack", "cheat")
// ============================================================
#import "menu_internal.h"
#import "ui.h"
#import "theme.h"

#include "util/config.h"
#include "game/features.h"
#include "common/log.h"

#pragma mark - FFVNMenuView

@interface FFVNMenuView () <UITableViewDataSource, UITableViewDelegate>
@end

@implementation FFVNMenuView

- (instancetype)initWithFrame:(CGRect)frame {
    self = [super initWithFrame:frame];
    if (!self) return nil;

    self.backgroundColor = th_bg();
    self.layer.cornerRadius = th_corner();
    self.layer.masksToBounds = YES;
    self.layer.borderWidth = 0.6;
    self.layer.borderColor = th_line().CGColor;

    CGFloat w = frame.size.width;

    /* ---- header ---- */
    UIView *header = [[UIView alloc] initWithFrame:CGRectMake(0, 0, w, 44)];
    header.backgroundColor = th_bg_alt();
    [self addSubview:header];

    UILabel *title = [[UILabel alloc] initWithFrame:CGRectMake(th_pad(), 0, w - 90, 44)];
    title.text = @"Settings";
    title.font = th_font_title();
    title.textColor = th_fg();
    [header addSubview:title];

    UIButton *close = [UIButton buttonWithType:UIButtonTypeSystem];
    close.frame = CGRectMake(w - 40, 8, 30, 28);
    [close setTitle:@"✕" forState:UIControlStateNormal];
    close.titleLabel.font = [UIFont systemFontOfSize:15 weight:UIFontWeightBold];
    [close setTitleColor:th_fg_dim() forState:UIControlStateNormal];
    [close addTarget:self action:@selector(closeTapped) forControlEvents:UIControlEventTouchUpInside];
    [header addSubview:close];

    /* kéo panel bằng header */
    UIPanGestureRecognizer *pan = [[UIPanGestureRecognizer alloc] initWithTarget:self action:@selector(headerPanned:)];
    [header addGestureRecognizer:pan];

    /* ---- tabs ---- */
    _tabs = [[UISegmentedControl alloc] initWithItems:@[@"Target", @"Visual", @"World", @"Hidden"]];
    _tabs.frame = CGRectMake(th_pad(), 52, w - th_pad() * 2, 30);
    _tabs.selectedSegmentIndex = 0;
    _tabs.selectedSegmentTintColor = th_accent();
    [_tabs addTarget:self action:@selector(tabChanged) forControlEvents:UIControlEventValueChanged];
    [self addSubview:_tabs];

    /* ---- table ---- */
    _table = [[UITableView alloc] initWithFrame:CGRectMake(0, 88, w, frame.size.height - 88)
                                          style:UITableViewStylePlain];
    _table.backgroundColor = [UIColor clearColor];
    _table.separatorColor = th_line();
    _table.separatorInset = UIEdgeInsetsMake(0, th_pad(), 0, th_pad());
    _table.dataSource = self;
    _table.delegate = self;
    _table.showsVerticalScrollIndicator = NO;
    _table.indicatorStyle = UIScrollViewIndicatorStyleWhite;
    [self addSubview:_table];

    _cells = [NSMutableArray array];
    _heights = [NSMutableArray array];
    _liveBlocks = [NSMutableArray array];

    /* ---- status ---- */
    _statusLabel = [[UILabel alloc] initWithFrame:CGRectMake(th_pad(), 0, w - th_pad() * 2, 12)];
    _statusLabel.font = th_font_mono();
    _statusLabel.textColor = th_fg_dim();
    _statusLabel.text = @"waiting...";

    [self reload];
    return self;
}

- (void)layoutSubviews {
    [super layoutSubviews];
    CGFloat w = self.bounds.size.width, h = self.bounds.size.height;
    _tabs.frame = CGRectMake(th_pad(), 52, w - th_pad() * 2, 30);
    _table.frame = CGRectMake(0, 88, w, h - 88);
}

- (void)closeTapped {
    ui_show(false);
}

- (void)headerPanned:(UIPanGestureRecognizer *)g {
    CGPoint d = [g translationInView:self.superview];
    if (g.state == UIGestureRecognizerStateBegan && self.superview) {
        [self.superview bringSubviewToFront:self];
    }
    CGPoint c = CGPointMake(self.center.x + d.x, self.center.y + d.y);
    CGSize s = self.superview ? self.superview.bounds.size : CGSizeMake(400, 800);
    CGFloat halfW = self.bounds.size.width / 2, halfH = self.bounds.size.height / 2;
    c.x = MAX(halfW + 4, MIN(s.width - halfW - 4, c.x));
    c.y = MAX(halfH + 4, MIN(s.height - halfH - 4, c.y));
    self.center = c;
    [g setTranslation:CGPointZero inView:self.superview];

    if (g.state == UIGestureRecognizerStateEnded) {
        g_cfg.menu_x = c.x;
        g_cfg.menu_y = c.y;
    }
}

- (void)tabChanged {
    self.tab = _tabs.selectedSegmentIndex;
    [self reload];
}

- (void)reload {
    [_cells removeAllObjects];
    [_heights removeAllObjects];
    [_liveBlocks removeAllObjects];

    if (!_table) return;

    switch (self.tab) {
        case 0: ui_build_aim(self);  break;
        case 1: ui_build_esp(self);  break;
        case 2: ui_build_misc(self); break;
        default: ui_build_stealth(self); break;
    }
    [_table reloadData];
    /* scroll về đầu tab mới */
    if ([_cells count]) [_table scrollToRowAtIndexPath:[NSIndexPath indexPathForRow:0 inSection:0]
                                        atScrollPosition:UITableViewScrollPositionTop animated:NO];
}

- (void)setStatus:(NSString *)s { _statusLabel.text = s; }

- (void)bumpLive {
    for (void (^b)(void) in _liveBlocks) b();
}

#pragma mark builder

- (void)addSection:(NSString *)title {
    FFVNSectionCell *c = [[FFVNSectionCell alloc] initWithStyle:UITableViewCellStyleDefault reuseIdentifier:nil];
    [c setTitle:title];
    [_cells addObject:c];
    [_heights addObject:@(24)];
}

- (void)addToggle:(NSString *)title value:(BOOL)v cb:(FFVNBoolCb)cb {
    FFVNToggleCell *c = [[FFVNToggleCell alloc] initWithStyle:UITableViewCellStyleDefault reuseIdentifier:nil];
    [c setTitle:title on:v];
    c.onChange = cb;
    [_cells addObject:c];
    [_heights addObject:@(th_row_h())];
}

- (void)addSlider:(NSString *)title min:(float)mn max:(float)mx
            value:(float)v fmt:(NSString *)fmt cb:(FFVNFloatCb)cb {
    FFVNSliderCell *c = [[FFVNSliderCell alloc] initWithStyle:UITableViewCellStyleDefault reuseIdentifier:nil];
    [c setTitle:title min:mn max:mx value:v fmt:fmt];
    c.onChange = cb;
    [_cells addObject:c];
    [_heights addObject:@(52)];
}

- (void)addSeg:(NSString *)title items:(NSArray<NSString *> *)items
      selected:(NSInteger)sel cb:(FFVNIntCb)cb {
    FFVNSegCell *c = [[FFVNSegCell alloc] initWithStyle:UITableViewCellStyleDefault reuseIdentifier:nil];
    [c setTitle:title items:items selected:sel];
    c.onChange = cb;
    [_cells addObject:c];
    [_heights addObject:@(56)];
}

- (void)addButton:(NSString *)title danger:(BOOL)danger cb:(FFVNAction)cb {
    FFVNButtonCell *c = [[FFVNButtonCell alloc] initWithStyle:UITableViewCellStyleDefault reuseIdentifier:nil];
    [c setTitle:title danger:danger];
    c.onTap = cb;
    [_cells addObject:c];
    [_heights addObject:@(44)];
}

- (void)addInfo:(NSString *)title value:(NSString *)value live:(NSString *(^)(void))live {
    FFVNInfoCell *c = [[FFVNInfoCell alloc] initWithStyle:UITableViewCellStyleDefault reuseIdentifier:nil];
    [c setTitle:title value:value];
    [_cells addObject:c];
    [_heights addObject:@(30)];
    if (live) {
        __weak FFVNInfoCell *wc = c;
        [_liveBlocks addObject:^{
            NSString *s = live();
            [wc setValueText:s ?: @"-"];
        }];
    }
}

#pragma mark table

- (NSInteger)tableView:(UITableView *)tv numberOfRowsInSection:(NSInteger)s {
    return (NSInteger)_cells.count;
}

- (CGFloat)tableView:(UITableView *)tv heightForRowAtIndexPath:(NSIndexPath *)ip {
    if (ip.row < (NSInteger)_heights.count)
        return [(NSNumber *)_heights[ip.row] floatValue];
    return th_row_h();
}

- (UITableViewCell *)tableView:(UITableView *)tv cellForRowAtIndexPath:(NSIndexPath *)ip {
    if (ip.row < (NSInteger)_cells.count) return _cells[ip.row];
    return [[UITableViewCell alloc] init];
}

- (void)tableView:(UITableView *)tv didSelectRowAtIndexPath:(NSIndexPath *)ip {
    [tv deselectRowAtIndexPath:ip animated:NO];
}

@end
