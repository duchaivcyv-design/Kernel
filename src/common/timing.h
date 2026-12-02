// ============================================================
// timing.h - đồng hồ đơn điệu + đếm frame
// ============================================================
#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

double ffvn_now_s(void);      // giây, monotonic
double ffvn_now_ms(void);
uint64_t ffvn_frame_id(void);
uint64_t ffvn_frame_tick(void);         // +1 và trả về id mới
float ffvn_dt(void);                    // dt giữa 2 tick, có clamp

#ifdef __cplusplus
}
#endif
