// ============================================================
// aimbot.h - vòng aim 1 tick (iOS layer)
// ============================================================
#pragma once

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

bool aim_init(void);

/* gọi 90Hz từ features loop */
void aim_frame(void);

/* reset trạng thái khoá target (khi đổi mode/bone/tắt aim) */
void aim_reset_state(void);

/* silent aim: ghi đè hướng bắn 1 frame (không kéo touch) */
void aim_silent_set(bool on);

/* chẩn đoán cho menu */
typedef struct {
    int   candidates;
    int   has_target;
    float last_delta_x;
    float last_delta_y;
    float last_dist;
    int   bone;
    int   drags;
    int   silent_writes;
} aim_diag_t;

const aim_diag_t *aim_diag(void);

#ifdef __cplusplus
}
#endif
