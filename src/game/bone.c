// ============================================================
// bone.c - toán xương + anim + dự đoán
//
// Ghi chú kỹ thuật (quan trọng, đọc trước khi sửa):
//  - Xương là con của nhau; "animated" nghĩa là pos thay đổi mỗi frame.
//    => KHÔNG cache vị trí xương giữa các frame, chỉ cache *offset field*
//       (offset của Transform trong object) và đọc lại mỗi frame.
//  - Velocity xương dùng EMA để tránh nhiễu do anim giật (ragdoll, teleport).
//  - Khi target chạy, head bob lên xuống ~4-9cm; nếu aim vào head tĩnh
//    thì tâm lệch. Vì vậy aim dùng bone_aim_point() có vel*lead.
// ============================================================
#include "bone.h"
#include "util/vecmath.h"

#include <string.h>

const bone_id k_bone_hist[BONE_HIST_COUNT] = {
    BONE_HEAD, BONE_NECK, BONE_CHEST, BONE_HIPS
};

static int hist_slot(bone_id id) {
    for (int i = 0; i < BONE_HIST_COUNT; i++)
        if (k_bone_hist[i] == id) return i;
    return -1;
}

void bone_reset(bone_state_t *b) {
    if (!b) return;
    memset(b, 0, sizeof(*b));
    for (int i = 0; i < BONE_HIST_COUNT; i++) rb3_reset(&b->hist[i]);
}

void bone_begin_frame(bone_state_t *b) {
    if (!b) return;
    memcpy(b->prev, b->pos, sizeof(b->pos));
    b->mask = 0;
    b->fresh = false;
}

void bone_set(bone_state_t *b, bone_id id, v3_t world_pos) {
    if (!b || id < 0 || id >= BONE_COUNT) return;
    b->pos[id] = world_pos;
    b->mask |= (1u << (unsigned)id);
    b->fresh = true;
}

void bone_mark_missing(bone_state_t *b, bone_id id) {
    if (!b || id < 0 || id >= BONE_COUNT) return;
    b->mask &= ~(1u << (unsigned)id);
}

bool bone_has(const bone_state_t *b, bone_id id) {
    if (!b || id < 0 || id >= BONE_COUNT) return false;
    return (b->mask & (1u << (unsigned)id)) != 0;
}

v3_t bone_pos(const bone_state_t *b, bone_id id) {
    v3_t z = {0, 0, 0};
    if (!b || id < 0 || id >= BONE_COUNT) return z;
    return b->pos[id];
}

v3_t bone_vel(const bone_state_t *b, bone_id id) {
    v3_t z = {0, 0, 0};
    if (!b || id < 0 || id >= BONE_COUNT) return z;
    return b->vel[id];
}

float bone_speed(const bone_state_t *b, bone_id id) {
    return v3_len(bone_vel(b, id));
}

/* Sau khi đọc xong 1 frame: cập nhật vận tốc, anim, lịch sử */
void bone_end_frame(bone_state_t *b, float now_s, float dt) {
    if (!b) return;
    if (dt <= 0.f) dt = 1.0f / 60.0f;
    if (dt > 0.5f) dt = 0.5f;

    b->frame++;
    b->last_sample_s = now_s;

    float sum_speed = 0.f;
    int   n = 0;

    for (int i = 0; i < BONE_COUNT; i++) {
        if (!(b->mask & (1u << (unsigned)i))) {
            /* xương mất dữ liệu: giảm dần vận tốc để không dự đoán sai */
            b->vel[i] = v3_scale(b->vel[i], 0.5f);
            continue;
        }

        v3_t dp = v3_sub(b->pos[i], b->prev[i]);
        v3_t inst = v3_scale(dp, 1.0f / dt);

        /* chặn outlier: xương không thể nhảy > 3m trong 1 frame */
        float sp = v3_len(inst);
        if (sp > 45.0f) inst = v3_scale(inst, 45.0f / sp);

        /* EMA alpha ~0.35: bám anim nhưng bỏ được spike 1 frame */
        const float alpha = 0.35f;
        b->vel[i].x += (inst.x - b->vel[i].x) * alpha;
        b->vel[i].y += (inst.y - b->vel[i].y) * alpha;
        b->vel[i].z += (inst.z - b->vel[i].z) * alpha;

        sum_speed += v3_len(b->vel[i]);
        n++;
    }

    /* root velocity = hips (hoặc spine nếu thiếu hips) */
    if (bone_has(b, BONE_HIPS))       b->root_vel = b->vel[BONE_HIPS];
    else if (bone_has(b, BONE_SPINE)) b->root_vel = b->vel[BONE_SPINE];
    else                              b->root_vel = v3_scale(b->root_vel, 0.8f);

    /* anim amount: chuẩn hoá theo tốc độ chạy tối đa ~9 m/s */
    float avg = (n > 0) ? (sum_speed / (float)n) : 0.f;
    float amt = avg / 9.0f;
    b->anim_amt = ffvn_clampf(amt, 0.f, 1.f);
    b->animated = (b->anim_amt > 0.08f) || (v3_len(b->root_vel) > 0.6f);

    /* chiều cao: hips -> head; nếu thiếu thì dùng khoảng cách foot->head */
    if (bone_has(b, BONE_HIPS) && bone_has(b, BONE_HEAD)) {
        float h = fabsf(b->pos[BONE_HEAD].y - b->pos[BONE_HIPS].y) * 1.62f;
        if (h > 0.8f && h < 2.6f) b->height = h;
    }

    /* lịch sử cho 4 xương chính */
    for (int i = 0; i < BONE_HIST_COUNT; i++) {
        bone_id id = k_bone_hist[i];
        if (bone_has(b, id)) rb3_push(&b->hist[i], b->pos[id], now_s);
    }
}

void bone_copy(bone_state_t *dst, const bone_state_t *src) {
    if (!dst || !src) return;
    memcpy(dst, src, sizeof(*dst));
}

int bone_resolved_count(const bone_state_t *b) {
    if (!b) return 0;
    int c = 0;
    for (int i = 0; i < BONE_COUNT; i++)
        if (b->mask & (1u << (unsigned)i)) c++;
    return c;
}

float bone_anim_amount(const bone_state_t *b) {
    return b ? b->anim_amt : 0.f;
}

/* ---------------- fallback chain ---------------- */

bone_id bone_fallback(const bone_state_t *b, bone_id want) {
    if (!b) return want;
    if (bone_has(b, want)) return want;

    /* tuỳ xương muốn mà lùi dần về phía cơ thể */
    switch (want) {
        case BONE_HEAD:
            if (bone_has(b, BONE_NECK))        return BONE_NECK;
            if (bone_has(b, BONE_UPPER_CHEST)) return BONE_UPPER_CHEST;
            if (bone_has(b, BONE_CHEST))       return BONE_CHEST;
            if (bone_has(b, BONE_SPINE))       return BONE_SPINE;
            if (bone_has(b, BONE_HIPS))        return BONE_HIPS;
            break;

        case BONE_NECK:
            if (bone_has(b, BONE_CHEST))       return BONE_CHEST;
            if (bone_has(b, BONE_SPINE))       return BONE_SPINE;
            if (bone_has(b, BONE_HIPS))        return BONE_HIPS;
            break;

        case BONE_CHEST:
        case BONE_UPPER_CHEST:
            if (bone_has(b, BONE_SPINE))       return BONE_SPINE;
            if (bone_has(b, BONE_HIPS))        return BONE_HIPS;
            break;

        case BONE_SPINE:
            if (bone_has(b, BONE_HIPS))        return BONE_HIPS;
            break;

        default:
            break;
    }

    /* cuối cùng: xương nào đọc được và gần tâm thân nhất */
    if (bone_has(b, BONE_CHEST)) return BONE_CHEST;
    if (bone_has(b, BONE_SPINE)) return BONE_SPINE;
    if (bone_has(b, BONE_HEAD))  return BONE_HEAD;
    return want;
}

/* ---------------- dự đoán ---------------- */

float bone_lead_time(float dist_m, float bullet_speed) {
    if (bullet_speed < 1.0f) bullet_speed = 780.0f;
    if (dist_m < 0.f) dist_m = 0.f;
    float t = dist_m / bullet_speed;
    /* đạn FF có bullet-drop + server tick ~ 30Hz -> cộng thêm 1 tick */
    t += 0.033f;
    return ffvn_clampf(t, 0.f, 0.45f);
}

static v3_t predict_with_hist(const bone_state_t *b, bone_id id, float lead_s) {
    int slot = hist_slot(id);
    if (slot >= 0 && rb3_count(&b->hist[slot]) >= 2)
        return rb3_extrapolate(&b->hist[slot], lead_s);

    /* không đủ lịch sử: dùng vận tốc EMA */
    v3_t v = b->vel[id];
    float sp = v3_len(v);
    const float kMax = 22.0f;
    if (sp > kMax) v = v3_scale(v, kMax / sp);
    return v3_add(b->pos[id], v3_scale(v, lead_s));
}

v3_t bone_aim_point(const bone_state_t *b, bone_id id, float lead_s) {
    if (!b) return v3_make(0, 0, 0);
    bone_id real = bone_fallback(b, id);
    if (!bone_has(b, real)) return v3_make(0, 0, 0);

    if (lead_s <= 0.001f) return b->pos[real];
    return predict_with_hist(b, real, lead_s);
}

v3_t bone_aim_point_offset(const bone_state_t *b, bone_id id, float lead_s,
                           float up, float fwd) {
    v3_t p = bone_aim_point(b, id, lead_s);
    if (!b) return p;

    /* hướng "lên" theo world up (FF dùng Y-up) */
    p.y += up;

    if (fabsf(fwd) > 0.001f) {
        /* hướng trước mặt target: từ hips -> head là trục dọc,
           trục ngang lấy từ 2 vai để suy ra hướng mặt */
        if (bone_has(b, BONE_L_SHOULDER) && bone_has(b, BONE_R_SHOULDER)) {
            v3_t l = b->pos[BONE_L_SHOULDER];
            v3_t r = b->pos[BONE_R_SHOULDER];
            v3_t side = v3_norm(v3_sub(r, l));
            v3_t upv  = v3_norm(v3_sub(b->pos[BONE_HEAD], b->pos[BONE_HIPS]));
            v3_t face = v3_norm(v3_cross(side, upv));
            if (v3_len(face) > 0.5f) p = v3_add(p, v3_scale(face, fwd));
        }
    }
    return p;
}
