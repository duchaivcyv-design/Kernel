// ============================================================
// anim.h - phân tích anim (thuần C): trạng thái di chuyển + bob đầu
// ============================================================
#pragma once

#include "bone.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    ANIM_IDLE = 0,
    ANIM_WALK,
    ANIM_RUN,
    ANIM_JUMP,
    ANIM_CROUCH,
    ANIM_PRONE,
    ANIM_UNKNOWN
} anim_kind_t;

typedef struct {
    anim_kind_t kind;
    float move_speed;      /* m/s theo mặt phẳng ngang */
    float vert_speed;      /* m/s trục Y */
    float bob_amp;         /* biên độ dao động đầu (m) */
    float bob_phase;       /* 0..1 */
    float height;          /* chiều cao ước lượng */
    bool  moving;
} anim_info_t;

/* phân tích từ bone state */
void  anim_analyze(const bone_state_t *b, anim_info_t *out);
const char *anim_kind_name(anim_kind_t k);

/* bù dao động đầu: trả offset cần cộng vào điểm aim khi target đang chạy */
v3_t  anim_head_bob_comp(const bone_state_t *b, float lead_s, anim_info_t *io);

/* hệ số nhân lead theo trạng thái anim (đang nhảy thì cần bù nhiều hơn) */
float anim_lead_mult(const bone_state_t *b);

#ifdef __cplusplus
}
#endif
