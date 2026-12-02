// ============================================================
// bone_ios.h - đọc xương từ IL2CPP ra bone_state_t
//   2 đường:
//     A. Animator.GetBoneTransform(HumanBodyBones)  -> chuẩn, có anim
//     B. duyệt Transform con theo tên ("Bip001 Head" ...) -> fallback
// ============================================================
#pragma once

#include "bone.h"
#include "il2cpp.h"

#ifdef __cplusplus
extern "C" {
#endif

/* bit mask xương */
#define BONE_MASK_CORE \
    ((1u << BONE_HEAD) | (1u << BONE_NECK) | (1u << BONE_CHEST) | \
     (1u << BONE_UPPER_CHEST) | (1u << BONE_SPINE) | (1u << BONE_HIPS))

#define BONE_MASK_ESP_CORE \
    (BONE_MASK_CORE | (1u << BONE_L_SHOULDER) | (1u << BONE_R_SHOULDER))

#define BONE_MASK_FULL 0xFFFFFFFFu

bool bone_ios_init(void);
bool bone_ios_ready(void);

/* đọc xương của 1 entity; mask = BONE_MASK_*; trả số xương đọc được */
int  bone_ios_read(void *entity, void *animator, void *root_tf,
                   bone_state_t *out, uint32_t mask);

/* đọc toàn bộ (dùng cho frame ESP) */
int  bone_ios_read_full(void *entity, void *animator, void *root_tf, bone_state_t *out);

/* lấy vị trí world của 1 Transform (dùng chung) */
bool bone_ios_tf_pos(void *transform, v3_t *out);

/* xoá cache khi entity chết / scene đổi */
void bone_ios_forget(void *entity);
void bone_ios_clear_cache(void);

/* chẩn đoán cho menu */
typedef struct {
    int animator_ok;
    int transform_ok;
    int last_bones;
    int cache_slots;
    int fast_calls;
    int slow_calls;
} bone_diag_t;

const bone_diag_t *bone_ios_diag(void);

#ifdef __cplusplus
}
#endif
