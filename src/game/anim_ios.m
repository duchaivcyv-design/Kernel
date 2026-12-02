// ============================================================
// anim_ios.m - đọc trạng thái Animator từ game (bổ sung cho anim.c)
//   - get_isHuman / get_speed
//   - phát hiện target có đang trong animation không
// ============================================================
#import <Foundation/Foundation.h>
#include <string.h>

#include "anim.h"
#include "anim_ios.h"
#include "il2cpp.h"
#include "layout.h"
#include "common/log.h"

static struct {
    il2_method_t mGetSpeed;
    il2_method_t mIsHuman;
    il2_method_t mGetCulling;
    bool inited;
    bool ok;
} A;

bool anim_ios_init(void) {
    if (A.inited) return A.ok;
    A.inited = true;

    il2_class_t k = il2_class(NS_UNITY, CLS_ANIMATOR);
    if (k) {
        A.mGetSpeed  = il2_method(k, MTH_ANIM_SPEED, 0);
        A.mIsHuman   = il2_method(k, MTH_ANIM_IS_HUMAN, 0);
        A.mGetCulling = il2_method(k, "get_cullingMode", 0);
    }
    A.ok = (A.mGetSpeed != NULL);
    LOGI("anim_ios: speed=%d human=%d", A.mGetSpeed != NULL, A.mIsHuman != NULL);
    return A.ok;
}

/* trả về system speed của Animator (0 = đang bị freeze) */
float anim_ios_speed(void *animator) {
    if (!animator || !A.mGetSpeed) return 1.0f;
    float v = 1.0f;
    if (il2_call_float(A.mGetSpeed, animator, &v)) return v;
    return 1.0f;
}

bool anim_ios_is_human(void *animator) {
    if (!animator || !A.mIsHuman) return false;
    int32_t v = 0;
    if (il2_call_i32(A.mIsHuman, animator, &v)) return v != 0;
    return false;
}

/* Gộp dữ liệu xương + animator -> anim_info_t hoàn chỉnh */
void anim_ios_full(const bone_state_t *b, void *animator, anim_info_t *out) {
    anim_analyze(b, out);
    if (!out) return;

    if (animator) {
        float sp = anim_ios_speed(animator);
        if (sp > 2.0f) sp = 2.0f;
        if (sp < 0.0f) sp = 0.0f;
        /* Animator.speed = 0 => model đang "chết đứng", không nên lead */
        if (sp < 0.05f && out->kind == ANIM_RUN) out->kind = ANIM_IDLE;
        out->move_speed *= sp;
    }
}
