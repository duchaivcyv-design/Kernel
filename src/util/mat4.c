// ============================================================
// mat4.c
// ============================================================
#include "mat4.h"
#include "vecmath.h"

m4_t m4_identity(void) {
    m4_t r;
    for (int i = 0; i < 16; i++) r.m[i] = (i % 5 == 0) ? 1.0f : 0.0f;
    return r;
}

m4_t m4_from_trs(v3_t pos, const float q[4], v3_t scale) {
    m4_t r;
    float x = q[0], y = q[1], z = q[2], w = q[3];
    float x2 = x + x, y2 = y + y, z2 = z + z;
    float xx = x * x2, xy = x * y2, xz = x * z2;
    float yy = y * y2, yz = y * z2, zz = z * z2;
    float wx = w * x2, wy = w * y2, wz = w * z2;

    r.m[0] = (1.0f - (yy + zz)) * scale.x;
    r.m[1] = (xy + wz) * scale.x;
    r.m[2] = (xz - wy) * scale.x;
    r.m[3] = 0.0f;

    r.m[4] = (xy - wz) * scale.y;
    r.m[5] = (1.0f - (xx + zz)) * scale.y;
    r.m[6] = (yz + wx) * scale.y;
    r.m[7] = 0.0f;

    r.m[8]  = (xz + wy) * scale.z;
    r.m[9]  = (yz - wx) * scale.z;
    r.m[10] = (1.0f - (xx + yy)) * scale.z;
    r.m[11] = 0.0f;

    r.m[12] = pos.x;
    r.m[13] = pos.y;
    r.m[14] = pos.z;
    r.m[15] = 1.0f;
    return r;
}

m4_t m4_mul(m4_t a, m4_t b) {
    m4_t r;
    for (int c = 0; c < 4; c++) {
        for (int rw = 0; rw < 4; rw++) {
            float s = 0.0f;
            for (int k = 0; k < 4; k++) s += a.m[k * 4 + rw] * b.m[c * 4 + k];
            r.m[c * 4 + rw] = s;
        }
    }
    return r;
}

v3_t m4_point(m4_t m, v3_t p) {
    return v3_make(m.m[0] * p.x + m.m[4] * p.y + m.m[8]  * p.z + m.m[12],
                   m.m[1] * p.x + m.m[5] * p.y + m.m[9]  * p.z + m.m[13],
                   m.m[2] * p.x + m.m[6] * p.y + m.m[10] * p.z + m.m[14]);
}

v3_t m4_dir(m4_t m, v3_t d) {
    return v3_make(m.m[0] * d.x + m.m[4] * d.y + m.m[8]  * d.z,
                   m.m[1] * d.x + m.m[5] * d.y + m.m[9]  * d.z,
                   m.m[2] * d.x + m.m[6] * d.y + m.m[10] * d.z);
}

v3_t m4_pos(m4_t m) {
    return v3_make(m.m[12], m.m[13], m.m[14]);
}

m4_t m4_transpose(m4_t m) {
    m4_t r;
    for (int c = 0; c < 4; c++)
        for (int rw = 0; rw < 4; rw++)
            r.m[c * 4 + rw] = m.m[rw * 4 + c];
    return r;
}
