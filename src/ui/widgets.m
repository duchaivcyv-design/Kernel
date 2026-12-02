// ============================================================
// widgets.m - implementation các cell
// ============================================================
#import "widgets.h"
#import "theme.h"

/* ---------- base ---------- */
@implementation FFVNBaseCell
- (instancetype)initWithStyle:(UITableViewCellStyle)style reuseIdentifier:(NSString *)rid {
    self = [super initWithStyle:style reuseIdentifier:rid];
    if (!self) return nil;
    self.backgroundColor = [UIColor clearColor];
    self.contentView.backgroundColor = [UIColor clearColor];
    self.selectionStyle = UITableViewCellSelectionStyleNone;
    _titleLabel = [[UILabel alloc] init];
    _titleLabel.font = th_font_body();
    _titleLabel.textColor = th_fg();
    _titleLabel.translatesAutoresizingMaskIntoConstraints = NO;
    [self.contentView addSubview:_titleLabel];
    return self;
}

- (void)layoutSubviews {
    [super layoutSubviews];
    CGFloat pad = th_pad();
    self.titleLabel.frame = CGRectMake(pad, 0, self.contentView.bounds.size.width * 0.5,
                                       self.contentView.bounds.size.height);
}
@end

/* ---------- toggle ---------- */
@implementation FFVNToggleCell {
    UISwitch *_sw;
}
- (instancetype)initWithStyle:(UITableViewCellStyle)style reuseIdentifier:(NSString *)rid {
    self = [super initWithStyle:style reuseIdentifier:rid];
    if (!self) return nil;
    _sw = [[UISwitch alloc] init];
    _sw.onTintColor = th_accent();
    _sw.transform = CGAffineTransformMakeScale(0.78, 0.78);
    [_sw addTarget:self action:@selector(changed) forControlEvents:UIControlEventValueChanged];
    [self.contentView addSubview:_sw];
    return self;
}
- (void)layoutSubviews {
    [super layoutSubviews];
    CGSize s = self.contentView.bounds.size;
    _sw.center = CGPointMake(s.width - th_pad() - _sw.bounds.size.width / 2, s.height / 2);
}
- (void)setTitle:(NSString *)title on:(BOOL)on {
    self.titleLabel.text = title;
    _sw.on = on;
}
- (void)changed {
    if (self.onChange) self.onChange(_sw.isOn);
}
@end

/* ---------- slider ---------- */
@implementation FFVNSliderCell {
    UISlider *_sl;
    UILabel  *_val;
    NSString *_fmt;
}
- (instancetype)initWithStyle:(UITableViewCellStyle)style reuseIdentifier:(NSString *)rid {
    self = [super initWithStyle:style reuseIdentifier:rid];
    if (!self) return nil;
    self.titleLabel.font = th_font_small();

    _val = [[UILabel alloc] init];
    _val.font = th_font_mono();
    _val.textColor = th_accent();
    _val.textAlignment = NSTextAlignmentRight;
    [self.contentView addSubview:_val];

    _sl = [[UISlider alloc] init];
    _sl.minimumTrackTintColor = th_accent();
    _sl.maximumTrackTintColor = th_line();
    [_sl addTarget:self action:@selector(changed) forControlEvents:UIControlEventValueChanged];
    [self.contentView addSubview:_sl];

    _fmt = @"%.2f";
    return self;
}
- (void)layoutSubviews {
    [super layoutSubviews];
    CGFloat w = self.contentView.bounds.size.width;
    CGFloat h = self.contentView.bounds.size.height;
    self.titleLabel.frame = CGRectMake(th_pad(), 2, w * 0.42, 14);
    _val.frame = CGRectMake(w - 78 - th_pad(), 2, 78, 14);
    _sl.frame = CGRectMake(th_pad() * 0.6, h * 0.42, w - th_pad() * 2, h * 0.5);
}
- (void)setTitle:(NSString *)title min:(float)mn max:(float)mx value:(float)v fmt:(NSString *)fmt {
    self.titleLabel.text = title;
    _sl.minimumValue = mn;
    _sl.maximumValue = mx;
    _sl.value = v;
    if (fmt) _fmt = fmt;
    _val.text = [NSString stringWithFormat:_fmt, v];
}
- (void)setValueSilently:(float)v { _sl.value = v; _val.text = [NSString stringWithFormat:_fmt, v]; }
- (void)changed {
    _val.text = [NSString stringWithFormat:_fmt, _sl.value];
    if (self.onChange) self.onChange(_sl.value);
}
@end

/* ---------- segmented ---------- */
@implementation FFVNSegCell {
    UISegmentedControl *_seg;
}
- (instancetype)initWithStyle:(UITableViewCellStyle)style reuseIdentifier:(NSString *)rid {
    self = [super initWithStyle:style reuseIdentifier:rid];
    if (!self) return nil;
    self.titleLabel.font = th_font_small();
    _seg = [[UISegmentedControl alloc] init];
    _seg.selectedSegmentIndex = 0;
    [_seg addTarget:self action:@selector(changed) forControlEvents:UIControlEventValueChanged];
    [self.contentView addSubview:_seg];
    return self;
}
- (void)layoutSubviews {
    [super layoutSubviews];
    CGFloat w = self.contentView.bounds.size.width;
    CGFloat h = self.contentView.bounds.size.height;
    self.titleLabel.frame = CGRectMake(th_pad(), 2, w - th_pad() * 2, 14);
    _seg.frame = CGRectMake(th_pad(), h * 0.42, w - th_pad() * 2, h * 0.46);
}
- (void)setTitle:(NSString *)title items:(NSArray<NSString *> *)items selected:(NSInteger)idx {
    self.titleLabel.text = title;
    [_seg removeAllSegments];
    for (NSUInteger i = 0; i < items.count; i++)
        [_seg insertSegmentWithTitle:items[i] atIndex:i animated:NO];
    if (idx >= 0 && idx < (NSInteger)items.count) _seg.selectedSegmentIndex = idx;
}
- (void)changed {
    if (self.onChange) self.onChange(_seg.selectedSegmentIndex);
}
@end

/* ---------- button ---------- */
@implementation FFVNButtonCell
- (instancetype)initWithStyle:(UITableViewCellStyle)style reuseIdentifier:(NSString *)rid {
    self = [super initWithStyle:style reuseIdentifier:rid];
    if (!self) return nil;
    self.titleLabel.textAlignment = NSTextAlignmentCenter;
    return self;
}
- (void)layoutSubviews {
    [super layoutSubviews];
    self.titleLabel.frame = self.contentView.bounds;
}
- (void)setTitle:(NSString *)title danger:(BOOL)danger {
    self.titleLabel.text = title;
    self.titleLabel.textColor = danger ? th_danger() : th_accent();
    self.titleLabel.font = [UIFont systemFontOfSize:14 weight:UIFontWeightSemibold];
}
- (void)setSelected:(BOOL)selected animated:(BOOL)animated {
    [super setSelected:selected animated:animated];
    if (selected && self.onTap) {
        UIImpactFeedbackGenerator *h = [[UIImpactFeedbackGenerator alloc] initWithStyle:UIImpactFeedbackStyleLight];
        [h impactOccurred];
        self.onTap();
    }
}
@end

/* ---------- info ---------- */
@implementation FFVNInfoCell {
    UILabel *_value;
}
- (instancetype)initWithStyle:(UITableViewCellStyle)style reuseIdentifier:(NSString *)rid {
    self = [super initWithStyle:style reuseIdentifier:rid];
    if (!self) return nil;
    self.titleLabel.font = th_font_small();
    self.titleLabel.textColor = th_fg_dim();
    _value = [[UILabel alloc] init];
    _value.font = th_font_mono();
    _value.textColor = th_fg();
    _value.textAlignment = NSTextAlignmentRight;
    [self.contentView addSubview:_value];
    return self;
}
- (void)layoutSubviews {
    [super layoutSubviews];
    CGFloat w = self.contentView.bounds.size.width;
    self.titleLabel.frame = CGRectMake(th_pad(), 0, w * 0.45, self.contentView.bounds.size.height);
    _value.frame = CGRectMake(w * 0.42, 0, w * 0.58 - th_pad(), self.contentView.bounds.size.height);
}
- (void)setTitle:(NSString *)title value:(NSString *)value {
    self.titleLabel.text = title;
    _value.text = value;
}
- (void)setValueText:(NSString *)value { _value.text = value; }
@end

/* ---------- section ---------- */
@implementation FFVNSectionCell
- (instancetype)initWithStyle:(UITableViewCellStyle)style reuseIdentifier:(NSString *)rid {
    self = [super initWithStyle:style reuseIdentifier:rid];
    if (!self) return nil;
    self.titleLabel.font = [UIFont systemFontOfSize:10.5 weight:UIFontWeightBold];
    self.titleLabel.textColor = th_fg_dim();
    return self;
}
- (void)setTitle:(NSString *)title {
    self.titleLabel.text = [title uppercaseString];
}
@end

UITableViewCell *ffvn_cell(NSString *cls, UITableView *tv) {
    UITableViewCell *c = [tv dequeueReusableCellWithIdentifier:cls];
    if (c) return c;
    if ([cls isEqualToString:@"toggle"]) return [[FFVNToggleCell alloc] initWithStyle:UITableViewCellStyleDefault reuseIdentifier:cls];
    if ([cls isEqualToString:@"slider"]) return [[FFVNSliderCell alloc] initWithStyle:UITableViewCellStyleDefault reuseIdentifier:cls];
    if ([cls isEqualToString:@"seg"])    return [[FFVNSegCell alloc] initWithStyle:UITableViewCellStyleDefault reuseIdentifier:cls];
    if ([cls isEqualToString:@"button"]) return [[FFVNButtonCell alloc] initWithStyle:UITableViewCellStyleDefault reuseIdentifier:cls];
    if ([cls isEqualToString:@"info"])   return [[FFVNInfoCell alloc] initWithStyle:UITableViewCellStyleDefault reuseIdentifier:cls];
    return [[FFVNSectionCell alloc] initWithStyle:UITableViewCellStyleDefault reuseIdentifier:cls];
}
