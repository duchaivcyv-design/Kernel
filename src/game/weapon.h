// ============================================================
// weapon.h - hệ số sửa thông số vũ khí (thuần C)
// ============================================================
#pragma once

#include "util/config.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    float recoil;      /* m_fRecoil */
    float spread;      /* m_fSpread */
    float fire_rate;   /* m_fFireRate (giây / phát) */
    float reload_time; /* m_fReloadTime */
    int   ammo;
    int   mag_size;
} weapon_vals_t;

/* áp config lên bản sao thông số; không ghi vào game */
void weapon_apply(weapon_vals_t *w, const cfg_t *c);

/* true nếu có bất kỳ mục weapon bật */
int weapon_any_on(const cfg_t *c);

#ifdef __cplusplus
}
#endif
