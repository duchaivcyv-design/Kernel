// ============================================================
// anim_ios.h
// ============================================================
#pragma once

#include "anim.h"

#ifdef __cplusplus
extern "C" {
#endif

bool  anim_ios_init(void);
float anim_ios_speed(void *animator);
bool  anim_ios_is_human(void *animator);
void  anim_ios_full(const bone_state_t *b, void *animator, anim_info_t *out);

#ifdef __cplusplus
}
#endif
