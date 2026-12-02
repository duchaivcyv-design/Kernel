// ============================================================
// bone.h - LÕI XƯƠNG + ANIM (thuần C, không phụ thuộc iOS)
//
// Mục đích: mỗi frame đọc vị trí world của từng xương từ game (IL2CPP),
// sau đó:
//   - tính vận tốc xương (EMA)  -> biết xương đang anim (chạy/nhảy/ngồi)
//   - lưu lịch sử 4 xương aim chính (head/neck/chest/hips)
//   - dự đoán vị trí xương sau lead_time (bắn đón đầu)
//   - fallback: head -> neck -> chest -> spine -> hips khi xương không đọc được
//
// Toàn bộ phần toán nằm ở đây để test được bằng gcc trên Linux.
// ============================================================
#pragma once

#include "common/types.h"
#include "common/ringbuf.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    BONE_HIPS = 0,
    BONE_SPINE,
    BONE_CHEST,
    BONE_UPPER_CHEST,
    BONE_NECK,
    BONE_HEAD,

    BONE_L_SHOULDER,
    BONE_L_UPPER_ARM,
    BONE_L_LOWER_ARM,
    BONE_L_HAND,

    BONE_R_SHOULDER,
    BONE_R_UPPER_ARM,
    BONE_R_LOWER_ARM,
    BONE_R_HAND,

    BONE_L_UPPER_LEG,
    BONE_L_LOWER_LEG,
    BONE_L_FOOT,

    BONE_R_UPPER_LEG,
    BONE_R_LOWER_LEG,
    BONE_R_FOOT,

    BONE_COUNT
} bone_id;

#define BONE_HIST_COUNT 4
extern const bone_id k_bone_hist[BONE_HIST_COUNT];

typedef struct {
    /* trạng thái hiện tại */
    v3_t  pos[BONE_COUNT];
    v3_t  prev[BONE_COUNT];
    v3_t  vel[BONE_COUNT];        /* m/s, EMA */
    uint32_t mask;                /* bit i = 1 -> pos[i] hợp lệ */

    /* lịch sử 4 xương chính để ngoại suy ổn định */
    rb3_t hist[BONE_HIST_COUNT];

    /* thông tin phụ */
    uint32_t frame;
    float    height;              /* ước lượng chiều cao (m) */
    float    anim_amt;            /* 0..1: mức chuyển động tổng thể */
    bool     animated;            /* anim_amt > ngưỡng */
    v3_t     root_vel;            /* vận tốc gốc (hips) */
    float    last_sample_s;       /* thời điểm lấy mẫu cuối */
    bool     fresh;               /* frame này có dữ liệu mới */
} bone_state_t;

/* ---- vòng đời ---- */
void bone_reset(bone_state_t *b);
void bone_begin_frame(bone_state_t *b);                     /* lưu prev, clear mask */
void bone_set(bone_state_t *b, bone_id id, v3_t world_pos); /* ghi vị trí 1 xương */
void bone_mark_missing(bone_state_t *b, bone_id id);
void bone_end_frame(bone_state_t *b, float now_s, float dt); /* tính vel/anim/hist */
void bone_copy(bone_state_t *dst, const bone_state_t *src);

/* ---- truy vấn ---- */
bool   bone_has(const bone_state_t *b, bone_id id);
v3_t   bone_pos(const bone_state_t *b, bone_id id);
v3_t   bone_vel(const bone_state_t *b, bone_id id);
float  bone_speed(const bone_state_t *b, bone_id id);
float  bone_anim_amount(const bone_state_t *b);

/* ---- aim helpers ---- */
/* chuỗi fallback khi xương ưu tiên không đọc được */
bone_id bone_fallback(const bone_state_t *b, bone_id want);

/* vị trí aim cuối cùng: pos + vel*lead (+ offset lên/xuống, trước/sau) */
v3_t bone_aim_point(const bone_state_t *b, bone_id id, float lead_s);
v3_t bone_aim_point_offset(const bone_state_t *b, bone_id id, float lead_s,
                           float up, float fwd);

/* thời gian bay đạn ước lượng (giây) */
float bone_lead_time(float dist_m, float bullet_speed);

/* đếm số xương đọc được (debug/UI) */
int bone_resolved_count(const bone_state_t *b);

#ifdef __cplusplus
}
#endif
