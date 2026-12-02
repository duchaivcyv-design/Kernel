// ============================================================
// camera.c - chiếu world -> screen từ cache camera
// ============================================================
#include "camera.h"
#include "il2cpp.h"
#include "layout.h"
#include "common/log.h"
#include "util/vecmath.h"
#include "util/quat.h"

#include <math.h>
#include <string.h>

static struct {
    il2_class_t  kCamera;
    il2_class_t  kTransform;
    il2_method_t mGetMain;
    il2_method_t mW2S;
    il2_method_t mGetTransform;
    il2_method_t mGetPos;
    il2_method_t mGetRot;
    il2_method_t mGetFov;
    bool         ok;
} C;

static struct {
    void   *cam;
    v3_t    pos;
    quat_t  rot;
    float   fov;
    float   sw, sh;
    bool    valid;
    bool    cached;
} G;

static int g_slow = 0;

int  camera_slow_calls(void) { return g_slow; }
bool camera_ready(void)      { return C.ok && G.cam != NULL; }
bool camera_cached(void)     { return G.cached && G.valid; }
float camera_fov(void)       { return G.fov; }
v3_t camera_pos(void)        { return G.pos; }
float camera_aspect(void)    { return (G.sh > 0) ? (G.sw / G.sh) : 1.0f; }

v2_t camera_screen(void) {
    v2_t s = { G.sw, G.sh };
    return s;
}

void camera_set_screen(float w, float h) {
    if (w > 0) G.sw = w;
    if (h > 0) G.sh = h;
}

bool camera_init(void) {
    if (C.ok) return true;

    C.kCamera   = il2_class(NS_UNITY, CLS_CAMERA);
    C.kTransform = il2_class(NS_UNITY, CLS_TRANSFORM);
    if (!C.kCamera || !C.kTransform) {
        LOGE("camera: khong tim thay class Camera/Transform");
        return false;
    }

    C.mGetMain      = il2_method(C.kCamera, MTH_GET_MAIN_CAMERA, 0);
    C.mW2S          = il2_method(C.kCamera, MTH_W2S, 1);
    /* Camera.transform là property get_transform */
    C.mGetTransform = il2_method(C.kCamera, MTH_GET_TRANSFORM, 0);
    C.mGetPos       = il2_method(C.kTransform, MTH_GET_POSITION, 0);
    C.mGetRot       = il2_method(C.kTransform, "get_rotation", 0);
    C.mGetFov       = il2_method(C.kCamera, "get_fieldOfView", 0);

    if (!C.mGetPos) {
        LOGE("camera: thieu get_position");
        return false;
    }

    if (G.sw <= 0 || G.sh <= 0) {
        G.sw = 390 * 2.0f;   /* fallback: iPhone 14 point * scale */
        G.sh = 844 * 2.0f;
    }
    C.ok = true;
    LOGI("camera: bind ok");
    return true;
}

/* đọc rotation qua get_rotation (trả boxed Quaternion) */
static quat_t read_rot(void *tf) {
    quat_t q = quat_identity();
    if (!C.mGetRot || !tf) return q;
    void *boxed = il2_call_obj(C.mGetRot, tf);
    if (!boxed) return q;
    /* Quaternion boxed: x,y,z,w tại 0x10,0x14,0x18,0x1C */
    int hdr = il2_header_size();
    q.x = il2_get_float(boxed, hdr + 0x0);
    q.y = il2_get_float(boxed, hdr + 0x4);
    q.z = il2_get_float(boxed, hdr + 0x8);
    q.w = il2_get_float(boxed, hdr + 0xC);
    return quat_norm(q);
}

void camera_tick(void) {
    if (!C.ok && !camera_init()) return;

    /* lấy camera nếu chưa có / đã chết */
    if (!G.cam || !il2_obj_is_alive(G.cam)) {
        G.cam = C.mGetMain ? il2_call_obj(C.mGetMain, NULL) : NULL;
        if (!G.cam) { G.valid = false; return; }
    }

    void *tf = C.mGetTransform ? il2_call_obj(C.mGetTransform, G.cam) : NULL;
    if (!tf) { G.valid = false; return; }

    v3_t pos;
    if (!il2_call_v3(C.mGetPos, tf, &pos)) { G.valid = false; return; }

    G.pos = pos;
    G.rot = read_rot(tf);

    if (C.mGetFov) {
        float f = 0;
        if (il2_call_float(C.mGetFov, G.cam, &f) && f > 5.0f && f < 170.0f)
            G.fov = f;
    }
    if (G.fov <= 0) G.fov = 70.0f;

    G.valid  = true;
    G.cached = true;
}

/* slow path: gọi Camera.WorldToScreenPoint */
static bool slow_w2s(v3_t w, v2_t *out) {
    if (!C.mW2S || !G.cam) return false;

    /* WorldToScreenPoint nhận Vector3 (struct 12 byte).
       il2_invoke nhận mảng con trỏ tới từng argument (struct = trỏ tới struct). */
    float v[3] = { w.x, w.y, w.z };
    void *args[1] = { v };
    void *exc = NULL;
    void *ret = il2_invoke(C.mW2S, G.cam, args, &exc);
    v3_t r;
    if (!il2_unbox_v3(ret, &r)) return false;

    out->x = r.x;
    out->y = G.sh - r.y;   /* Unity gốc dưới-trái -> iOS gốc trên-trái */
    g_slow++;
    return true;
}

bool camera_w2s(v3_t world, v2_t *out) {
    if (!out) return false;
    if (!C.ok && !camera_init()) return false;
    if (!G.cam) camera_tick();
    if (!G.cam) return false;

    if (!G.valid) {
        return slow_w2s(world, out);
    }

    /* vector từ camera tới điểm, đưa vào hệ trục camera */
    v3_t d = v3_sub(world, G.pos);
    quat_t inv = quat_norm((quat_t){ -G.rot.x, -G.rot.y, -G.rot.z, G.rot.w });
    v3_t v = quat_rotate(inv, d);

    /* Unity: camera nhìn +Z. Điểm phía sau -> không chiếu */
    if (v.z <= 0.05f) return false;

    float fov_rad = G.fov * 0.01745329252f;
    float f = 1.0f / tanf(fov_rad * 0.5f);
    float aspect = camera_aspect();

    float ndc_x = (v.x * f / aspect) / v.z;
    float ndc_y = (v.y * f) / v.z;

    out->x = (ndc_x * 0.5f + 0.5f) * G.sw;
    out->y = (0.5f - ndc_y * 0.5f) * G.sh;

    /* lọc toạ độ vô lý (điểm quá xa / trước mặt nhưng ngoài màn hình lớn) */
    if (!isfinite(out->x) || !isfinite(out->y)) return false;
    if (out->x < -G.sw * 2 || out->x > G.sw * 3) return false;
    if (out->y < -G.sh * 2 || out->y > G.sh * 3) return false;

    return true;
}
