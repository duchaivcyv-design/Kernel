// ============================================================
// theme.m - 3 style: tối / sáng / kính mờ
// ============================================================
#import "theme.h"

static int g_style = 0;

void th_set_style(int style) { g_style = (style < 0 || style > 2) ? 0 : style; }

UIColor *th_bg(void) {
    switch (g_style) {
        case 1: return [UIColor colorWithWhite:0.97 alpha:0.98];
        case 2: return [UIColor colorWithWhite:0.08 alpha:0.55];
        default: return [UIColor colorWithWhite:0.07 alpha:0.96];
    }
}

UIColor *th_bg_alt(void) {
    switch (g_style) {
        case 1: return [UIColor colorWithWhite:0.92 alpha:1.0];
        case 2: return [UIColor colorWithWhite:0.15 alpha:0.30];
        default: return [UIColor colorWithWhite:0.11 alpha:1.0];
    }
}

UIColor *th_fg(void) {
    return g_style == 1 ? [UIColor colorWithWhite:0.08 alpha:1.0]
                        : [UIColor colorWithWhite:0.96 alpha:1.0];
}

UIColor *th_fg_dim(void) {
    return g_style == 1 ? [UIColor colorWithWhite:0.35 alpha:1.0]
                        : [UIColor colorWithWhite:0.60 alpha:1.0];
}

UIColor *th_accent(void) {
    switch (g_style) {
        case 1: return [UIColor colorWithRed:0.10 green:0.45 blue:0.95 alpha:1.0];
        case 2: return [UIColor colorWithRed:0.35 green:0.85 blue:1.00 alpha:1.0];
        default: return [UIColor colorWithRed:0.20 green:0.80 blue:0.55 alpha:1.0];
    }
}

UIColor *th_accent2(void) {
    return g_style == 1 ? [UIColor colorWithRed:0.85 green:0.25 blue:0.30 alpha:1.0]
                        : [UIColor colorWithRed:1.00 green:0.55 blue:0.20 alpha:1.0];
}

UIColor *th_danger(void) {
    return [UIColor colorWithRed:0.95 green:0.25 blue:0.25 alpha:1.0];
}

UIColor *th_line(void) {
    return g_style == 1 ? [UIColor colorWithWhite:0.0 alpha:0.08]
                        : [UIColor colorWithWhite:1.0 alpha:0.08];
}

UIFont *th_font_body(void)  { return [UIFont systemFontOfSize:13.5 weight:UIFontWeightMedium]; }
UIFont *th_font_small(void) { return [UIFont systemFontOfSize:11.0 weight:UIFontWeightRegular]; }
UIFont *th_font_title(void) { return [UIFont systemFontOfSize:16.0 weight:UIFontWeightBold]; }
UIFont *th_font_mono(void)  { return [UIFont monospacedSystemFontOfSize:11.0 weight:UIFontWeightRegular]; }

CGFloat th_corner(void) { return 14.0; }
CGFloat th_row_h(void)  { return 40.0; }
CGFloat th_pad(void)    { return 12.0; }
