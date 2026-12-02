// ============================================================
// quat.c
// ============================================================
#include "quat.h"
#include "vecmath.h"

quat_t quat_identity(void) { quat_t q = {0, 0, 0, 1}; return q; }

quat_t quat_from_euler(float dx, float dy, float dz) {
    float hx = ffvn_deg2rad(dx) * 0.5f;
    float hy = ffvn_deg2rad(dy) * 0.5f;
    float hz = ffvn_deg2rad(dz) * 0.5f;

    float cx = cosf(hx), sx = sinf(hx);
    float cy = cosf(hy), sy = sinf(hy);
    float cz = cosf(hz), sz = sinf(hz);

    quat_t q;
    // Unity: ZXY
    q.w = cx * cy * cz + sx * sy * sz;
    q.x = sx * cy * cz + cx * sy * sz;
    q.y = cx * sy * cz - sx * cy * sz;
    q.z = cx * cy * sz - sx * sy * cz;
    return quat_norm(q);
}

quat_t quat_norm(quat_t q) {
    float n = sqrtf(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    if (n < FFVN_EPS) return quat_identity();
    float inv = 1.0f / n;
    quat_t r = {q.x * inv, q.y * inv, q.z * inv, q.w * inv};
    return r;
}

quat_t quat_mul(quat_t a, quat_t b) {
    quat_t r;
    r.w = a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z;
    r.x = a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y;
    r.y = a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x;
    r.z = a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w;
    return r;
}

quat_t quat_slerp(quat_t a, quat_t b, float t) {
    float cosom = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
    quat_t bb = b;
    if (cosom < 0.0f) {
        cosom = -cosom;
        bb.x = -b.x; bb.y = -b.y; bb.z = -b.z; bb.w = -b.w;
    }
    float s0, s1;
    if (1.0f - cosom > 1e-4f) {
        float omega = acosf(cosom);
        float sinom = sinf(omega);
        s0 = sinf((1.0f - t) * omega) / sinom;
        s1 = sinf(t * omega) / sinom;
    } else {
        s0 = 1.0f - t;
        s1 = t;
    }
    quat_t r;
    r.x = s0 * a.x + s1 * bb.x;
    r.y = s0 * a.y + s1 * bb.y;
    r.z = s0 * a.z + s1 * bb.z;
    r.w = s0 * a.w + s1 * bb.w;
    return quat_norm(r);
}

v3_t quat_rotate(quat_t q, v3_t v) {
    // v' = q * v * q^-1, dạng tối ưu
    float qx = q.x, qy = q.y, qz = q.z, qw = q.w;
    float tx = 2.0f * (qy * v.z - qz * v.y);
    float ty = 2.0f * (qz * v.x - qx * v.z);
    float tz = 2.0f * (qx * v.y - qy * v.x);

    return v3_make(v.x + qw * tx + (qy * tz - qz * ty),
                   v.y + qw * ty + (qz * tx - qx * tz),
                   v.z + qw * tz + (qx * ty - qy * tx));
}

v3_t quat_to_euler_deg(quat_t q) {
    float sinr_cosp = 2.0f * (q.w * q.x + q.y * q.z);
    float cosr_cosp = 1.0f - 2.0f * (q.x * q.x + q.y * q.y);
    float roll = atan2f(sinr_cosp, cosr_cosp);

    float sinp = 2.0f * (q.w * q.y - q.z * q.x);
    float pitch;
    if (fabsf(sinp) >= 1.0f) pitch = copysignf(1.5707963f, sinp);
    else pitch = asinf(sinp);

    float siny_cosp = 2.0f * (q.w * q.z + q.x * q.y);
    float cosy_cosp = 1.0f - 2.0f * (q.y * q.y + q.z * q.z);
    float yaw = atan2f(siny_cosp, cosy_cosp);

    const float kRad2Deg = 57.29577951f;
    return v3_make(roll * kRad2Deg, pitch * kRad2Deg, yaw * kRad2Deg);
}
