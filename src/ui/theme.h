// ============================================================
// theme.h - màu / font / kích thước dùng chung cho menu
// ============================================================
#pragma once

#import <UIKit/UIKit.h>

#ifdef __cplusplus
extern "C" {
#endif

/* --- màu --- */
UIColor *th_bg(void);            /* nền panel */
UIColor *th_bg_alt(void);        /* nền hàng xen kẽ */
UIColor *th_fg(void);            /* chữ chính */
UIColor *th_fg_dim(void);        /* chữ phụ */
UIColor *th_accent(void);        /* màu nhấn (tuỳ style) */
UIColor *th_accent2(void);
UIColor *th_danger(void);
UIColor *th_line(void);

/* --- font --- */
UIFont *th_font_body(void);
UIFont *th_font_small(void);
UIFont *th_font_title(void);
UIFont *th_font_mono(void);

/* --- kích thước --- */
CGFloat th_corner(void);
CGFloat th_row_h(void);
CGFloat th_pad(void);

/* áp style (0 tối, 1 sáng, 2 trong suốt) */
void th_set_style(int style);

#ifdef __cplusplus
}
#endif
