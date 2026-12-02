// ============================================================
// widgets.h - các hàng (cell) dùng lại trong menu
//
// Không dùng UITableView cell mặc định vì style mặc định trông "hệ thống"
// quá, dễ bị nhận ra. Ở đây tự vẽ:
//   FFVNToggleCell  : tiêu đề + UISwitch
//   FFVNSliderCell  : tiêu đề + giá trị + UISlider
//   FFVNSegCell     : tiêu đề + UISegmentedControl
//   FFVNButtonCell  : nút (chạy action + haptic nhẹ)
//   FFVNInfoCell    : tiêu đề trái, giá trị phải (mono)
//   FFVNSectionCell : tiêu đề nhóm
// ============================================================
#pragma once

#import <UIKit/UIKit.h>

@interface FFVNBaseCell : UITableViewCell
@property (nonatomic, strong) UILabel *titleLabel;
@end

typedef void (^FFVNAction)(void);
typedef void (^FFVNBoolCb)(BOOL);
typedef void (^FFVNFloatCb)(float);
typedef void (^FFVNIntCb)(NSInteger);

@interface FFVNToggleCell : FFVNBaseCell
@property (nonatomic, copy) FFVNBoolCb onChange;
- (void)setTitle:(NSString *)title on:(BOOL)on;
@end

@interface FFVNSliderCell : FFVNBaseCell
@property (nonatomic, copy) FFVNFloatCb onChange;
- (void)setTitle:(NSString *)title min:(float)mn max:(float)mx value:(float)v fmt:(NSString *)fmt;
- (void)setValueSilently:(float)v;
@end

@interface FFVNSegCell : FFVNBaseCell
@property (nonatomic, copy) FFVNIntCb onChange;
- (void)setTitle:(NSString *)title items:(NSArray<NSString *> *)items selected:(NSInteger)idx;
@end

@interface FFVNButtonCell : FFVNBaseCell
@property (nonatomic, copy) FFVNAction onTap;
- (void)setTitle:(NSString *)title danger:(BOOL)danger;
@end

@interface FFVNInfoCell : FFVNBaseCell
- (void)setTitle:(NSString *)title value:(NSString *)value;
- (void)setValueText:(NSString *)value;
@end

@interface FFVNSectionCell : FFVNBaseCell
- (void)setTitle:(NSString *)title;
@end

/* tạo cell nhanh với reuse id riêng */
UITableViewCell *ffvn_cell(NSString *cls, UITableView *tv);
