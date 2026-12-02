// ============================================================
// mat4.h - ma trận 4x4 (column-major như UnityEngine.Matrix4x4)
//  - Dùng để lấy vị trí world của xương từ localToWorldMatrix
//    (nhanh hơn gọi Transform.get_position qua il2cpp ~8 lần)
// ============================================================
#pragma once

#include "common/types.h"

#ifdef __cplusplus
extern "C" {
#endif

m4_t  m4_identity(void);
m4_t  m4_from_trs(v3_t pos, const float q[4], v3_t scale);
m4_t  m4_mul(m4_t a, m4_t b);
v3_t  m4_point(m4_t m, v3_t p);        // biến đổi điểm (w = 1)
v3_t  m4_dir(m4_t m, v3_t d);          // biến đổi vector (w = 0)
v3_t  m4_pos(m4_t m);                  // cột thứ 4
m4_t  m4_transpose(m4_t m);

#ifdef __cplusplus
}
#endif
