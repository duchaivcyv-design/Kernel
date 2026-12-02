// ============================================================
// weapon.c
// ============================================================
#include "weapon.h"

void weapon_apply(weapon_vals_t *w, const cfg_t *c) {
    if (!w || !c) return;

    if (c->no_recoil) w->recoil = 0.0f;
    if (c->no_spread) w->spread = 0.0f;

    if (c->fast_fire && w->fire_rate > 0.001f) {
        w->fire_rate = w->fire_rate / (c->fire_rate_mult > 0.1f ? c->fire_rate_mult : 1.0f);
        if (w->fire_rate < 0.02f) w->fire_rate = 0.02f;
    }

    if (c->no_reload) w->reload_time = 0.0f;

    if (c->inf_ammo) {
        if (w->mag_size < 30) w->mag_size = 30;
        w->ammo = w->mag_size;
    }
}

int weapon_any_on(const cfg_t *c) {
    if (!c) return 0;
    return c->no_recoil || c->no_spread || c->fast_fire || c->no_reload || c->inf_ammo;
}
