// ============================================================
// hid_event.m - inject touch qua IOHIDEventSystemClient
//
// Luồng:
//   IOHIDEventSystemClientCreateWithType(kIOHIDEventSystemClientTypeSimple)
//   IOHIDEventCreateDigitizerFingerEvent(..., touch=1, ...)
//   IOHIDEventSystemClientDispatchEvent(client, event)
//
// Lưu ý: API private -> phải dlsym, không link trực tiếp, để app không chết
// nếu Apple đổi tên hàm ở iOS mới.
// ============================================================
#import <Foundation/Foundation.h>
#import <UIKit/UIKit.h>
#include <dlfcn.h>
#include <math.h>
#include <unistd.h>
#include <mach/mach_time.h>

#include "hid_event.h"
#include "../common/log.h"

typedef void *IOHIDEventRef;
typedef void *IOHIDEventSystemClientRef;

/* con trỏ hàm private */
static IOHIDEventSystemClientRef (*p_create_client)(CFAllocatorRef, int);
static void (*p_dispatch)(IOHIDEventSystemClientRef, IOHIDEventRef);
static IOHIDEventRef (*p_finger_event)(CFAllocatorRef, uint64_t, uint32_t, uint32_t,
                                       uint32_t, uint32_t, double, double, double,
                                       double, double, int, int, uint32_t);
static IOHIDEventRef (*p_digitizer_event)(CFAllocatorRef, uint64_t, uint32_t, uint32_t,
                                          uint32_t, uint32_t, double, double, double,
                                          double, double, int, int, uint32_t);

static IOHIDEventSystemClientRef g_client = NULL;
static int   g_state = 0;          /* 0 chưa thử, 1 OK, -1 fail */
static float g_sw = 0, g_sh = 0;
static int   g_down = 0;
static uint32_t g_index = 7;       /* finger index tuỳ ý, ổn định giữa các event */

bool hid_ready(void) { return g_state == 1; }

void hid_set_screen_size(float w, float h) {
    if (w > 0 && h > 0) { g_sw = w; g_sh = h; }
}

static void ensure_screen(void) {
    if (g_sw > 0 && g_sh > 0) return;
    CGRect r = [UIScreen mainScreen].bounds;
    g_sw = r.size.width;
    g_sh = r.size.height;
    if (g_sw <= 0) g_sw = 390;
    if (g_sh <= 0) g_sh = 844;
}

bool hid_init(void) {
    if (g_state != 0) return g_state == 1;
    g_state = -1;

    void *iokit = dlopen("/System/Library/Frameworks/IOKit.framework/IOKit", RTLD_LAZY);
    if (!iokit) {
        LOGE("hid: khong mo duoc IOKit");
        return false;
    }

    p_create_client = (void *)dlsym(iokit, "IOHIDEventSystemClientCreate");
    p_dispatch      = (void *)dlsym(iokit, "IOHIDEventSystemClientDispatchEvent");
    p_finger_event  = (void *)dlsym(iokit, "IOHIDEventCreateDigitizerFingerEvent");
    p_digitizer_event = (void *)dlsym(iokit, "IOHIDEventCreateDigitizerEvent");

    if (!p_create_client || !p_dispatch || !p_finger_event) {
        LOGE("hid: thieu symbol (client=%p dispatch=%p finger=%p)",
             (void *)p_create_client, (void *)p_dispatch, (void *)p_finger_event);
        return false;
    }

    /* type 1 = kIOHIDEventSystemClientTypeSimple */
    g_client = p_create_client(kCFAllocatorDefault, 1);
    if (!g_client) {
        LOGE("hid: tao client fail");
        return false;
    }

    ensure_screen();
    g_state = 1;
    LOGI("hid: init OK (%.0fx%.0f)", g_sw, g_sh);
    return true;
}

/* mask: 1 = range (touch), 2 = touch (down/up) */
void hid_inject(int phase, v2_t p) {
    if (g_state != 1 && !hid_init()) return;
    ensure_screen();

    /* Unity đọc toạ độ theo pixel màn hình; clamp trong biên */
    double x = p.x;
    double y = p.y;
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x > g_sw) x = g_sw;
    if (y > g_sh) y = g_sh;

    uint64_t ts = mach_absolute_time();

    /* eventMask: kIOHIDDigitizerEventRange | kIOHIDDigitizerEventTouch */
    uint32_t event_mask = 0x3;   /* range + touch */
    uint32_t button_mask = 0x1;

    IOHIDEventRef ev = NULL;

    if (phase == 0) {
        g_down = 1;
        ev = p_finger_event(kCFAllocatorDefault, ts, g_index, g_index,
                            event_mask, button_mask,
                            x, y, 0.0, 1.0, 0.0, 1, 1, 0);
    } else if (phase == 1) {
        /* move: chỉ range, không touch (touch chỉ xuất hiện ở down/up) */
        ev = p_finger_event(kCFAllocatorDefault, ts, g_index, g_index,
                            0x1, 0, x, y, 0.0, 1.0, 0.0, 1, g_down, 0);
    } else {
        g_down = 0;
        ev = p_finger_event(kCFAllocatorDefault, ts, g_index, g_index,
                            event_mask, 0,
                            x, y, 0.0, 0.0, 0.0, 0, 0, 0);
    }

    if (!ev) { LOGE("hid: tao event fail phase=%d", phase); return; }
    p_dispatch(g_client, ev);
    CFRelease(ev);
}

void hid_begin(v2_t p) { hid_inject(0, p); }
void hid_move(v2_t p)  { hid_inject(1, p); }
void hid_end(v2_t p)   { hid_inject(2, p); }

void hid_tap(v2_t p, float hold_ms) {
    hid_begin(p);
    if (hold_ms > 0) usleep((useconds_t)(hold_ms * 1000.0f));
    hid_end(p);
}

void hid_swipe(v2_t from, v2_t to, float duration_ms) {
    if (duration_ms < 8) duration_ms = 8;
    const int steps = 12;
    hid_begin(from);
    for (int i = 1; i <= steps; i++) {
        float t = (float)i / steps;
        v2_t p = { from.x + (to.x - from.x) * t, from.y + (to.y - from.y) * t };
        usleep((useconds_t)(duration_ms * 1000.0f / steps));
        hid_move(p);
    }
    hid_end(to);
}
