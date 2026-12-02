// ============================================================
// il2cpp.m - binding + helper đọc/ghi object
// ============================================================
#import <Foundation/Foundation.h>
#import <dlfcn.h>
#import <mach-o/dyld.h>
#include <string.h>
#include <stdio.h>

#include "il2cpp.h"
#include "common/log.h"

/* ---------------- function signatures ---------------- */
typedef il2_domain_t (*fn_domain_get)(void);
typedef void         (*fn_thread_attach)(il2_domain_t);
typedef uint32_t     (*fn_image_count)(void);
typedef il2_image_t  (*fn_image_get)(uint32_t);
typedef const char  *(*fn_image_name)(il2_image_t);
typedef il2_class_t  (*fn_class_from_name)(il2_image_t, const char *, const char *);
typedef il2_class_t  (*fn_class_from_name_ns)(il2_image_t, const char *, const char *);
typedef il2_field_t  (*fn_class_field)(il2_class_t, const char *);
typedef int          (*fn_field_offset)(il2_field_t);
typedef il2_method_t (*fn_class_method)(il2_class_t, const char *, int);
typedef void *       (*fn_method_ptr)(il2_method_t);
typedef void *       (*fn_runtime_invoke)(il2_method_t, void *, void **, void **); // <-- ĐÃ SỬA DÒNG NÀY
typedef il2_class_t  (*fn_object_class)(void *);
typedef const char  *(*fn_class_name)(il2_class_t);

static il2_method_t B_MTH_GET_NAME = NULL;
static bool        B_NAME_TRIED = false;

static struct {
    fn_domain_get      domain_get;
    fn_thread_attach   thread_attach;
    fn_image_count     image_count;
    fn_image_get       image_get;
    fn_image_name      image_name;
    fn_class_from_name class_from_name;
    fn_class_field     class_field;
    fn_field_offset    field_offset;
    fn_class_method    class_method;
    fn_method_ptr      method_ptr;
    fn_runtime_invoke  runtime_invoke;
    fn_object_class    object_class;
    fn_class_name      class_name;
} I;

static bool     g_ready = false;
static uint64_t g_base  = 0;
static char     g_err[160];
static bool     g_header_comp = true;   /* il2cpp_field_get_offset đã gồm 0x10 header */

const char *il2_last_error(void) { return g_err; }
bool il2_ready(void) { return g_ready; }
uint64_t il2_base(void) { return g_base; }
int il2_header_size(void) { return 0x10; }
void il2_set_header_compensation(bool on) { g_header_comp = on; }

static void seterr(const char *s) {
    strncpy(g_err, s, sizeof(g_err) - 1);
    g_err[sizeof(g_err) - 1] = 0;
}

/* tìm 1 export trong danh sách image đã load (UnityFramework thường là image riêng) */
static void *find_sym(const char *name) {
    void *p = dlsym(RTLD_DEFAULT, name);
    if (p) return p;

    uint32_t n = _dyld_image_count();
    for (uint32_t i = 0; i < n; i++) {
        const char *img = _dyld_get_image_name(i);
        if (!img) continue;
        if (!strstr(img, "UnityFramework") && !strstr(img, "Unity")) continue;
        void *h = dlopen(img, RTLD_NOW | RTLD_NOLOAD);
        if (!h) continue;
        void *s = dlsym(h, name);
        if (s) return s;
    }
    return NULL;
}

bool il2_init(void) {
    if (g_ready) return true;

    I.domain_get      = (fn_domain_get)find_sym("il2cpp_domain_get");
    I.thread_attach   = (fn_thread_attach)find_sym("il2cpp_thread_attach");
    I.image_count     = (fn_image_count)find_sym("il2cpp_image_get_count");
    I.image_get       = (fn_image_get)find_sym("il2cpp_get_image_from_index");
    I.image_name      = (fn_image_name)find_sym("il2cpp_image_get_name");
    I.class_from_name = (fn_class_from_name)find_sym("il2cpp_class_from_name");
    I.class_field     = (fn_class_field)find_sym("il2cpp_class_get_field_from_name");
    I.field_offset    = (fn_field_offset)find_sym("il2cpp_field_get_offset");
    I.class_method    = (fn_class_method)find_sym("il2cpp_class_get_method_from_name");
    I.method_ptr      = (fn_method_ptr)find_sym("il2cpp_method_get_pointer");
    I.runtime_invoke  = (fn_runtime_invoke)find_sym("il2cpp_runtime_invoke");
    I.object_class    = (fn_object_class)find_sym("il2cpp_object_get_class");
    I.class_name      = (fn_class_name)find_sym("il2cpp_class_get_name");

    if (!I.domain_get || !I.class_from_name || !I.class_field || !I.field_offset) {
        seterr("missing il2cpp exports");
        return false;
    }

    /* base của image chứa il2cpp (dùng cho pattern scan AC) */
    uint32_t n = _dyld_image_count();
    for (uint32_t i = 0; i < n; i++) {
        const char *name = _dyld_get_image_name(i);
        if (name && strstr(name, "UnityFramework")) {
            g_base = (uint64_t)_dyld_get_image_header(i);
            break;
        }
    }

    il2_attach();
    g_ready = true;
    LOGI("il2 bind ok base=%p", (void *)g_base);
    return true;
}

void il2_attach(void) {
    if (!I.domain_get || !I.thread_attach) return;
    il2_domain_t d = I.domain_get();
    if (d) I.thread_attach(d);
}

/* ---------------- reflection ---------------- */

il2_class_t il2_class(const char *ns, const char *name) {
    if (!g_ready || !name) return NULL;
    uint32_t n = I.image_count ? I.image_count() : 0;
    for (uint32_t i = 0; i < n; i++) {
        il2_image_t img = I.image_get(i);
        if (!img) continue;
        const char *in = I.image_name ? I.image_name(img) : NULL;
        if (in && !strstr(in, "Assembly-CSharp")) continue;
        il2_class_t k = I.class_from_name(img, ns ? ns : "", name);
        if (k) return k;
    }
    /* fallback: quét mọi image (game nhét code vào module phụ) */
    for (uint32_t i = 0; i < n; i++) {
        il2_image_t img = I.image_get(i);
        if (!img) continue;
        il2_class_t k = I.class_from_name(img, ns ? ns : "", name);
        if (k) return k;
    }
    return NULL;
}

il2_method_t il2_method(il2_class_t k, const char *name, int argc) {
    if (!g_ready || !k || !name || !I.class_method) return NULL;
    return I.class_method(k, name, argc);
}

il2_method_t il2_method_sig(il2_class_t k, const char *name, const char *const *argtypes, int argc) {
    (void)argtypes;
    return il2_method(k, name, argc);
}

il2_field_t il2_field(il2_class_t k, const char *name) {
    if (!g_ready || !k || !name || !I.class_field) return NULL;
    return I.class_field(k, name);
}

int il2_field_offset(il2_class_t k, const char *name) {
    il2_field_t f = il2_field(k, name);
    if (!f || !I.field_offset) return -1;
    return I.field_offset(f);
}

int il2_cache_resolve(il2_class_t k, const char *name, il2_fcache_t *c) {
    if (!c) return -1;
    if (c->ok) return c->off;
    int off = il2_field_offset(k, name);
    if (off < 0) return -1;
    c->off = off;
    c->ok  = 1;
    return off;
}

int il2_field_offset_cached(il2_class_t k, const char *name, int *cache) {
    if (!cache) return -1;
    if (*cache >= 0) return *cache;
    int off = il2_field_offset(k, name);
    if (off >= 0) *cache = off;
    return off;
}

/* ---------------- đọc/ghi ---------------- */

static inline uint8_t *field_ptr(void *obj, int off) {
    if (!obj || off < 0) return NULL;
    /* il2cpp_field_get_offset trên đa số bản Unity đã tính từ base object (gồm 0x10 header).
       Nếu bản bạn dùng trả offset tính từ sau header, gọi il2_set_header_compensation(false). */
    if (!g_header_comp) off += 0x10;
    return (uint8_t *)obj + off;
}

bool il2_ptr_ok(void *p) {
    if (!p) return false;
    uintptr_t v = (uintptr_t)p;
    if (v < 0x10000000ULL) return false;         /* vùng thấp gần như chắc chắn invalid */
    if (v & 0x7) return false;                   /* object luôn align 8 */
    return true;
}

bool il2_obj_is_alive(void *obj) {
    return il2_ptr_ok(obj);
}

il2_object_t il2_get_obj(void *obj, int off) {
    uint8_t *p = field_ptr(obj, off);
    if (!p) return NULL;
    void *v = *(void **)p;
    return il2_ptr_ok(v) ? v : NULL;
}

float il2_get_float(void *obj, int off) {
    uint8_t *p = field_ptr(obj, off);
    return p ? *(float *)p : 0.f;
}

int32_t il2_get_i32(void *obj, int off) {
    uint8_t *p = field_ptr(obj, off);
    return p ? *(int32_t *)p : 0;
}

int64_t il2_get_i64(void *obj, int off) {
    uint8_t *p = field_ptr(obj, off);
    return p ? *(int64_t *)p : 0;
}

bool il2_get_bool(void *obj, int off) {
    uint8_t *p = field_ptr(obj, off);
    return p ? (*(uint8_t *)p != 0) : false;
}

v3_t il2_get_v3(void *obj, int off) {
    v3_t r = {0, 0, 0};
    uint8_t *p = field_ptr(obj, off);
    if (!p) return r;
    r.x = *(float *)(p + 0);
    r.y = *(float *)(p + 4);
    r.z = *(float *)(p + 8);
    return r;
}

void il2_set_float(void *obj, int off, float v) {
    uint8_t *p = field_ptr(obj, off);
    if (p) *(float *)p = v;
}

void il2_set_i32(void *obj, int off, int32_t v) {
    uint8_t *p = field_ptr(obj, off);
    if (p) *(int32_t *)p = v;
}

void il2_set_bool(void *obj, int off, bool v) {
    uint8_t *p = field_ptr(obj, off);
    if (p) *(uint8_t *)p = v ? 1 : 0;
}

void il2_set_v3(void *obj, int off, v3_t v) {
    uint8_t *p = field_ptr(obj, off);
    if (!p) return;
    *(float *)(p + 0) = v.x;
    *(float *)(p + 4) = v.y;
    *(float *)(p + 8) = v.z;
}

const char *il2_obj_class_name(void *obj) {
    if (!g_ready || !obj || !I.object_class || !I.class_name) return "?";
    il2_class_t k = I.object_class(obj);
    if (!k) return "?";
    const char *n = I.class_name(k);
    return n ? n : "?";
}

/* ---------------- invoke ---------------- */

void *il2_invoke(il2_method_t m, void *obj, void **params, void **exc) {
    if (!g_ready || !m || !I.runtime_invoke) return NULL;
    void *r = I.runtime_invoke(m, obj, params, exc);
    return r;
}

bool il2_unbox_v3(void *boxed, v3_t *out) {
    if (!out) return false;
    out->x = out->y = out->z = 0.f;
    if (!il2_ptr_ok(boxed)) return false;
    const uint8_t *p = (const uint8_t *)boxed;
    out->x = *(const float *)(p + 0x10);
    out->y = *(const float *)(p + 0x14);
    out->z = *(const float *)(p + 0x18);
    return true;
}

bool il2_string_utf8(void *il2str, char *out, int cap) {
    if (!out || cap <= 0) return false;
    out[0] = 0;
    if (!il2_ptr_ok(il2str)) return false;

    const uint8_t *p = (const uint8_t *)il2str;
    int32_t len = *(const int32_t *)(p + 0x10);
    if (len <= 0 || len > 256) return false;

    const uint16_t *u = (const uint16_t *)(p + 0x14);
    int o = 0;
    for (int i = 0; i < len && o < cap - 1; i++) {
        uint16_t c = u[i];
        if (c < 0x80) {
            out[o++] = (char)c;
        } else if (c < 0x800) {
            if (o + 2 > cap - 1) break;
            out[o++] = (char)(0xC0 | (c >> 6));
            out[o++] = (char)(0x80 | (c & 0x3F));
        } else {
            if (o + 3 > cap - 1) break;
            out[o++] = (char)(0xE0 | (c >> 12));
            out[o++] = (char)(0x80 | ((c >> 6) & 0x3F));
            out[o++] = (char)(0x80 | (c & 0x3F));
        }
    }
    out[o] = 0;
    return o > 0;
}

const char *il2_obj_name(void *obj) {
    static char buf[96];
    buf[0] = 0;
    if (!g_ready || !obj) return buf;

    if (!B_NAME_TRIED) {
        B_NAME_TRIED = true;
        il2_class_t k = il2_class("UnityEngine", "Object");
        if (k) B_MTH_GET_NAME = il2_method(k, "get_name", 0);
    }
    if (!B_MTH_GET_NAME) return buf;

    void *s = il2_call_obj(B_MTH_GET_NAME, obj);
    il2_string_utf8(s, buf, sizeof(buf));
    return buf;
}

void *il2_method_ptr(il2_method_t m) {
    if (!g_ready || !m || !I.method_ptr) return NULL;
    return I.method_ptr(m);
}

/* Gọi methodPointer trực tiếp.
   Lưu ý ABI arm64: method instance có tham số ẩn MethodInfo* ở cuối;
   kiểu trả về struct 3 float (Vector3) là HFA -> trả trong s0..s2, khớp C struct. */
typedef struct { float x, y, z; } v3ret_t;
typedef void  (*call_void_t)(void *, void *);
typedef float (*call_f_t)(void *, void *);
typedef int   (*call_i_t)(void *, void *);
typedef v3ret_t (*call_v3_t)(void *, void *);
typedef void *(*call_obj_t)(void *, void *);
typedef v3ret_t (*call_v3_1_t)(void *, void *, void *);
typedef void *(*call_obj_1_t)(void *, void *, void *);

bool il2_call_void(il2_method_t m, void *obj) {
    void *fp = il2_method_ptr(m);
    if (!fp) return false;
    ((call_void_t)fp)(obj, m);
    return true;
}

bool il2_call_float(il2_method_t m, void *obj, float *out) {
    void *fp = il2_method_ptr(m);
    if (!fp) return false;
    float v = ((call_f_t)fp)(obj, m);
    if (out) *out = v;
    return true;
}

bool il2_call_i32(il2_method_t m, void *obj, int32_t *out) {
    void *fp = il2_method_ptr(m);
    if (!fp) return false;
    int v = ((call_i_t)fp)(obj, m);
    if (out) *out = v;
    return true;
}

bool il2_call_v3(il2_method_t m, void *obj, v3_t *out) {
    void *fp = il2_method_ptr(m);
    if (!fp) return false;
    v3ret_t v = ((call_v3_t)fp)(obj, m);
    if (out) { out->x = v.x; out->y = v.y; out->z = v.z; }
    return true;
}

bool il2_call_v3_1(il2_method_t m, void *obj, void *a0, v3_t *out) {
    void *fp = il2_method_ptr(m);
    if (!fp) return false;
    v3ret_t v = ((call_v3_1_t)fp)(obj, a0, m);
    if (out) { out->x = v.x; out->y = v.y; out->z = v.z; }
    return true;
}

void *il2_call_obj(il2_method_t m, void *obj) {
    void *fp = il2_method_ptr(m);
    if (!fp) return NULL;
    return ((call_obj_t)fp)(obj, m);
}

void *il2_call_obj_1(il2_method_t m, void *obj, void *a0) {
    void *fp = il2_method_ptr(m);
    if (!fp) return NULL;
    return ((call_obj_1_t)fp)(obj, a0, m);
}
