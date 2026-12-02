// ============================================================
// types.h - kiểu cơ bản dùng chung, KHÔNG phụ thuộc iOS
// ============================================================
#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

typedef struct { float x, y; }      v2_t;
typedef struct { float x, y, z; }   v3_t;
typedef struct { float x, y, z, w; } v4_t;

typedef struct {
    float m[16];   // column-major, giống Unity Matrix4x4
} m4_t;

typedef struct {
    v2_t a, b;
} seg2_t;

#define FFVN_EPS 1e-5f

#ifdef __cplusplus
#define FFVN_EXTERN_C extern "C"
#else
#define FFVN_EXTERN_C extern
#endif
