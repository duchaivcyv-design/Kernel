// ============================================================
// il2cpp.h - binding IL2CPP runtime (iOS / UnityFramework)
//
// Nguyên tắc:
//  - KHÔNG hardcode địa chỉ API: resolve bằng dlsym trên UnityFramework.
//  - KHÔNG hardcode offset field: resolve bằng tên qua il2_field_offset().
//  - Mọi thao tác đọc object đi qua read_ptr/read_i32... có kiểm tra,
//    để game update lệch field không làm crash ngay.
// ============================================================
#pragma once

#include <stdint.h>
#include <stdbool.h>

#include "common/types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef void *il2_class_t;
typedef void *il2_method_t;
typedef void *il2_field_t;
typedef void *il2_object_t;
typedef void *il2_image_t;
typedef void *il2_domain_t;
typedef void *il2_assembly_t;

/* ---------- init ---------- */
bool     il2_init(void);
bool     il2_ready(void);
uint64_t il2_base(void);
const char *il2_last_error(void);

/* ---------- reflection ---------- */
il2_class_t  il2_class(const char *ns, const char *name);
il2_method_t il2_method(il2_class_t k, const char *name, int argc);
il2_method_t il2_method_sig(il2_class_t k, const char *name, const char *const *argtypes, int argc);
il2_field_t  il2_field(il2_class_t k, const char *name);
int          il2_field_offset(il2_class_t k, const char *name);
int          il2_field_offset_cached(il2_class_t k, const char *name, int *cache);

/* ---------- field cache tiện dụng ---------- */
typedef struct {
    int off;
    int ok;
} il2_fcache_t;

int  il2_cache_resolve(il2_class_t k, const char *name, il2_fcache_t *c);
#define ILCACHE(c, k, n) il2_cache_resolve((k), (n), &(c))

/* ---------- object access ---------- */
il2_object_t il2_get_obj(void *obj, int off);
float        il2_get_float(void *obj, int off);
int32_t      il2_get_i32(void *obj, int off);
int64_t      il2_get_i64(void *obj, int off);
bool         il2_get_bool(void *obj, int off);
v3_t         il2_get_v3(void *obj, int off);
void         il2_set_float(void *obj, int off, float v);
void         il2_set_i32(void *obj, int off, int32_t v);
void         il2_set_bool(void *obj, int off, bool v);
void         il2_set_v3(void *obj, int off, v3_t v);

/* object thuộc tính: lấy class + tên */
const char *il2_obj_class_name(void *obj);
bool        il2_obj_is_alive(void *obj);
/* kiểm tra con trỏ có đọc được (không crash) - chỉ check null/align/rác */
bool        il2_ptr_ok(void *p);

/* ---------- invoke ---------- */
void *il2_invoke(il2_method_t m, void *obj, void **params, void **exc);
/* Vector3 trả về dạng boxed object -> đọc x,y,z ở 0x10/0x14/0x18 */
bool il2_unbox_v3(void *boxed, v3_t *out);
/* Il2CppString* -> UTF-8 */
bool il2_string_utf8(void *il2str, char *out, int cap);
/* tên object (UnityEngine.Object.get_name), trả buffer tĩnh */
const char *il2_obj_name(void *obj);
/* gọi nhanh method trả về float/int/bool/void (không cấp phát) */
bool il2_call_void(il2_method_t m, void *obj);
bool il2_call_float(il2_method_t m, void *obj, float *out);
bool il2_call_i32(il2_method_t m, void *obj, int32_t *out);
bool il2_call_v3(il2_method_t m, void *obj, v3_t *out);
bool il2_call_v3_1(il2_method_t m, void *obj, void *a0, v3_t *out);
void *il2_call_obj(il2_method_t m, void *obj);
void *il2_call_obj_1(il2_method_t m, void *obj, void *a0);

/* gọi method = methodPointer trực tiếp (nhanh, không alloc) */
void *il2_method_ptr(il2_method_t m);

void il2_attach(void);

/* offset header object (IL2CPP: 0x10 trên 64-bit) */
int  il2_header_size(void);
void il2_set_header_compensation(bool on);

#ifdef __cplusplus
}
#endif
