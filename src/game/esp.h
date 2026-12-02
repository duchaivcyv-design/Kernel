// ============================================================
// esp.h - dựng dữ liệu ESP mỗi frame và đẩy sang overlay
// ============================================================
#pragma once

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

bool esp_init(void);
void esp_frame(void);

int  esp_last_count(void);
int  esp_last_bones(void);
bool esp_projection_ok(void);

#ifdef __cplusplus
}
#endif
