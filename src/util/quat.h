// ============================================================
// quat.h - quaternion cho transform xương (Unity dùng quaternion)
// ============================================================
#pragma once

#include "common/types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct { float x, y, z, w; } quat_t;

quat_t quat_identity(void);
quat_t quat_from_euler(float deg_x, float deg_y, float deg_z);
quat_t quat_norm(quat_t q);
quat_t quat_mul(quat_t a, quat_t b);
quat_t quat_slerp(quat_t a, quat_t b, float t);
v3_t   quat_rotate(quat_t q, v3_t v);
// Góc xoay (độ) quanh từng trục, dùng cho aim theo góc
v3_t   quat_to_euler_deg(quat_t q);

#ifdef __cplusplus
}
#endif
