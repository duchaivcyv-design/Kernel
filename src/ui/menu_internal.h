// ============================================================
// menu_internal.h - interface dùng chung giữa các file menu
// ============================================================
#pragma once

#import <UIKit/UIKit.h>
#import "widgets.h"

@interface FFVNMenuView : UIView

@property (nonatomic, strong) UITableView         *table;
@property (nonatomic, strong) UILabel             *statusLabel;
@property (nonatomic, strong) UISegmentedControl  *tabs;
@property (nonatomic, strong) NSMutableArray      *cells;
@property (nonatomic, strong) NSMutableArray      *heights;
@property (nonatomic, strong) NSMutableArray      *liveBlocks;   /* ^(){ cập nhật giá trị } */
@property (nonatomic, assign) NSInteger            tab;

- (void)reload;                    /* dựng lại theo tab hiện tại */
- (void)setStatus:(NSString *)s;
- (void)bumpLive;                  /* gọi các block cập nhật số liệu */

/* builder */
- (void)addSection:(NSString *)title;
- (void)addToggle:(NSString *)title value:(BOOL)v cb:(FFVNBoolCb)cb;
- (void)addSlider:(NSString *)title min:(float)mn max:(float)mx
            value:(float)v fmt:(NSString *)fmt cb:(FFVNFloatCb)cb;
- (void)addSeg:(NSString *)title items:(NSArray<NSString *> *)items
      selected:(NSInteger)sel cb:(FFVNIntCb)cb;
- (void)addButton:(NSString *)title danger:(BOOL)danger cb:(FFVNAction)cb;
- (void)addInfo:(NSString *)title value:(NSString *)value live:(NSString *(^)(void))live;

@end

/* mỗi tab dựng nội dung của mình */
void ui_build_aim(FFVNMenuView *v);
void ui_build_esp(FFVNMenuView *v);
void ui_build_misc(FFVNMenuView *v);
void ui_build_stealth(FFVNMenuView *v);

/* overlay ESP */
bool overlay_init(void);
void overlay_set_enabled(bool on);
bool overlay_enabled(void);
void overlay_push_items(void *items, int count);   /* esp_item_t* */
void overlay_set_fov(float radius, bool on);
void overlay_refresh(void);
