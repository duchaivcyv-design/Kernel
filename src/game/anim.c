// ============================================================
// anim.c - phân tích chuyển động từ dữ liệu xương
// ============================================================
#include "anim.h"
#include "util/vecmath.h"

#include <math.h>
#include <string.h>

void anim_analyze(const bone_state_t *b, anim_info_t *out) {
    if (!out) return;
    memset(out, 0, sizeof(*out));
    out->kind = ANIM_UNKNOWN;
    if (!b) return;

    out->height = b->height > 0.5f ? b->height : 1.8f;

    if (bone_has(b, BONE_HIPS)) {
        v3_t v = b->vel[BONE_HIPS];
        float h = sqrtf(v.x * v.x + v.z * v.z);
        out->move_speed = h;
        out->vert_speed = v.y;
    }

    /* bob đầu: dao động trục Y trong cửa sổ lịch sử */
    for (int i = 0; i < BONE_HIST_COUNT; i++) {
        if (k_bone_hist[i] != BONE_HEAD) continue;
        const rb3_t *r = &b->hist[i];
        if (rb3_count(r) >= 3) {
            float lo = 1e9f, hi = -1e9f;
            for (int k = 0; k < rb3_count(r); k++) {
                int idx = (r->head - k + RB_CAP * 2) % RB_CAP;
                float y = r->v[idx].y;
                if (y < lo) lo = y;
                if (y > hi) hi = y;
            }
            out->bob_amp = (hi - lo) * 0.5f;
        }
        break;
    }

    /* phase: dùng vận tốc dọc để suy pha (đi lên / đi xuống) */
    if (bone_has(b, BONE_HEAD)) {
        float vy = b->vel[BONE_HEAD].y;
        out->bob_phase = vy > 0.2f ? 0.25f : (vy < -0.2f ? 0.75f : 0.0f);
    }

    bool prone   = out->height < 1.05f;
    bool crouch  = out->height >= 1.05f && out->height < 1.55f;
    bool jumping = fabsf(out->vert_speed) > 2.2f;

    if (jumping)                       out->kind = ANIM_JUMP;
    else if (prone)                    out->kind = ANIM_PRONE;
    else if (crouch && out->move_speed < 0.8f) out->kind = ANIM_CROUCH;
    else if (out->move_speed > 5.2f)   out->kind = ANIM_RUN;
    else if (out->move_speed > 0.7f)   out->kind = ANIM_WALK;
    else                               out->kind = ANIM_IDLE;

    out->moving = (out->kind == ANIM_WALK || out->kind == ANIM_RUN ||
                   out->kind == ANIM_JUMP);
}

const char *anim_kind_name(anim_kind_t k) {
    switch (k) {
        case ANIM_IDLE:   return "Idle";
        case ANIM_WALK:   return "Walk";
        case ANIM_RUN:    return "Run";
        case ANIM_JUMP:   return "Jump";
        case ANIM_CROUCH: return "Crouch";
        case ANIM_PRONE:  return "Prone";
        default:          return "?";
    }
}

v3_t anim_head_bob_comp(const bone_state_t *b, float lead_s, anim_info_t *io) {
    v3_t z = {0, 0, 0};
    if (!b || !bone_has(b, BONE_HEAD)) return z;

    anim_info_t local;
    anim_info_t *ai = io ? io : &local;
    if (!io || ai->kind == ANIM_UNKNOWN) anim_analyze(b, ai);

    /* đứng yên: không cần bù */
    if (!ai->moving) return z;

    /* ngoại suy dao động: dùng vận tốc dọc hiện tại * lead -> bám đúng đầu
       thay vì aim vào vị trí trung bình (đây chính là cái làm lệch đầu khi chạy) */
    float vy = b->vel[BONE_HEAD].y;
    float comp = vy * (lead_s > 0.f ? lead_s : 0.02f);

    /* thêm phần bù nửa biên độ theo pha để không bị trễ 1 frame */
    float phase_shift = (ai->bob_phase > 0.5f) ? -0.5f : 0.5f;
    comp += sinf(ffvn_deg2rad(90.0f * phase_shift)) * ai->bob_amp * 0.25f;

    z.y = ffvn_clampf(comp, -0.12f, 0.12f);
    return z;
}

float anim_lead_mult(const bone_state_t *b) {
    if (!b) return 1.0f;
    anim_info_t ai;
    anim_analyze(b, &ai);
    switch (ai.kind) {
        case ANIM_RUN:  return 1.15f;
        case ANIM_JUMP: return 1.35f;
        case ANIM_WALK: return 1.05f;
        case ANIM_IDLE: return 1.0f;
        default:        return 0.95f;
    }
}
