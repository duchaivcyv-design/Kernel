// ============================================================
// ringbuf.h - ring buffer 3 chiều cho lịch sử vị trí xương (dự đoán chuyển động)
// ============================================================
#pragma once

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define RB_CAP 8

typedef struct {
    v3_t   v[RB_CAP];
    float  t[RB_CAP];      // timestamp (giây)
    int    head;           // index phần tử mới nhất
    int    count;
} rb3_t;

void   rb3_reset(rb3_t *r);
void   rb3_push(rb3_t *r, v3_t p, float now_s);
v3_t   rb3_latest(const rb3_t *r);            // phần tử mới nhất (zero nếu rỗng)
int    rb3_count(const rb3_t *r);
// Vận tốc trung bình trên toàn bộ cửa sổ (m/s)
v3_t   rb3_velocity(const rb3_t *r);
// Vận tốc tức thời giữa 2 mẫu cuối, có EMA để giảm nhiễu
v3_t   rb3_velocity_ema(const rb3_t *r, float alpha, v3_t *state);
// Ngoại suy vị trí sau dt giây bằng vận tốc cửa sổ (ổn định hơn 2 mẫu)
v3_t   rb3_extrapolate(const rb3_t *r, float dt);

#ifdef __cplusplus
}
#endif
