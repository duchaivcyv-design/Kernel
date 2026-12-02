// ============================================================
// bone_ios.m - đọc xương thật từ IL2CPP
//
// Hai đường đọc:
//   A) Animator.GetBoneTransform(HumanBodyBones)   -> có anim, chuẩn nhất
//   B) BFS Transform con + so tên ("Bip001 Head")  -> khi game không dùng
//      Animator humanoid hoặc field animator đổi tên
//
// Tối ưu:
//   - Transform* của từng xương cache theo entity (chỉ resolve 1 lần).
//   - Mỗi frame chỉ gọi get_position trên xương cần (mask).
//   - Cache được làm mới mỗi 2s hoặc khi thiếu xương (respawn / đổi skin).
// ============================================================
#import <Foundation/Foundation.h>
#include <string.h>
#include <ctype.h>
#include <stdint.h>

#include "bone_ios.h"
#include "layout.h"
#include "entity.h"
#include "common/log.h"
#include "common/timing.h"
#include "util/vecmath.h"

/* ---------- kiểu gọi trực tiếp methodPointer (arm64) ---------- */
typedef struct { float x, y, z; } v3r_t;
typedef void *(*fn_get_bone)(void *self, int32_t bone, void *method);
typedef v3r_t (*fn_get_pos)(void *self, void *method);
typedef void *(*fn_call_obj_i)(void *self, int32_t a, void *method);
typedef int32_t (*fn_call_i)(void *self, void *method);

/* ---------- HumanBodyBones ---------- */
static const int k_human_bone[BONE_COUNT] = {
    /* HIPS        */ 0,
    /* SPINE       */ 7,
    /* CHEST       */ 8,
    /* UPPER_CHEST */ 54,
    /* NECK        */ 9,
    /* HEAD        */ 10,

    /* L_SHOULDER  */ 11,
    /* L_UPPER_ARM */ 13,
    /* L_LOWER_ARM */ 15,
    /* L_HAND      */ 17,

    /* R_SHOULDER  */ 12,
    /* R_UPPER_ARM */ 14,
    /* R_LOWER_ARM */ 16,
    /* R_HAND      */ 18,

    /* L_UPPER_LEG */ 1,
    /* L_LOWER_LEG */ 3,
    /* L_FOOT      */ 5,

    /* R_UPPER_LEG */ 2,
    /* R_LOWER_LEG */ 4,
    /* R_FOOT      */ 6,
};

static struct {
    il2_class_t  kAnimator;
    il2_class_t  kTransform;
    il2_method_t mGetBone;
    il2_method_t mGetPos;
    il2_method_t mGetMatrix;
    il2_method_t mGetChild;
    il2_method_t mChildCount;
    bool         inited;
    bool         ok;
} B;

/* ---------- cache ---------- */
typedef struct {
    void    *ent;
    void    *tf[BONE_COUNT];
    uint32_t resolved_frame;
    double   resolved_at;
    bool     used;
} bcache_t;

static bcache_t g_bc[ENT_MAX];
static bone_diag_t g_diag;

bool bone_ios_ready(void) { return B.ok; }
const bone_diag_t *bone_ios_diag(void) { return &g_diag; }

bool bone_ios_init(void) {
    if (B.inited) return B.ok;
    B.inited = true;

    B.kAnimator  = il2_class(NS_UNITY, CLS_ANIMATOR);
    B.kTransform = il2_class(NS_UNITY, CLS_TRANSFORM);

    if (B.kAnimator)  B.mGetBone = il2_method(B.kAnimator, MTH_GET_BONE_TRANSFORM, 1);
    if (B.kTransform) {
        B.mGetPos     = il2_method(B.kTransform, MTH_GET_POSITION, 0);
        B.mGetMatrix  = il2_method(B.kTransform, MTH_GET_L2W, 0);
        B.mGetChild   = il2_method(B.kTransform, MTH_TRANSFORM_CHILD, 1);
        B.mChildCount = il2_method(B.kTransform, MTH_TRANSFORM_COUNT, 0);
    }

    B.ok = (B.kTransform != NULL) && (B.mGetPos != NULL);
    g_diag.animator_ok  = (B.mGetBone != NULL);
    g_diag.transform_ok = (B.mGetPos != NULL);

    LOGI("bone_ios: animator=%d transform=%d", g_diag.animator_ok, g_diag.transform_ok);
    return B.ok;
}

/* ---------- đọc vị trí Transform ---------- */

bool bone_ios_tf_pos(void *transform, v3_t *out) {
    if (!transform || !out) return false;

    /* đường nhanh: gọi methodPointer trực tiếp, không cấp phát */
    void *fp = B.mGetPos ? il2_method_ptr(B.mGetPos) : NULL;
    if (fp) {
        g_diag.fast_calls++;
        v3r_t r = ((fn_get_pos)fp)(transform, B.mGetPos);
        if (isfinite(r.x) && isfinite(r.y) && isfinite(r.z) &&
            fabsf(r.x) < 1e6f && fabsf(r.y) < 1e6f && fabsf(r.z) < 1e6f) {
            out->x = r.x; out->y = r.y; out->z = r.z;
            return true;
        }
    }

    /* đường chậm: runtime_invoke -> object boxed -> unbox */
    if (B.mGetPos) {
        g_diag.slow_calls++;
        void *boxed = il2_invoke(B.mGetPos, transform, NULL, NULL);
        if (boxed && il2_unbox_v3(boxed, out)) return true;
    }

    /* cuối cùng: đọc localToWorldMatrix (cột 4 = vị trí world) */
    if (B.mGetMatrix) {
        void *boxed = il2_invoke(B.mGetMatrix, transform, NULL, NULL);
        if (il2_ptr_ok(boxed)) {
            const uint8_t *p = (const uint8_t *)boxed;
            out->x = *(const float *)(p + 0x10 + 48);
            out->y = *(const float *)(p + 0x10 + 52);
            out->z = *(const float *)(p + 0x10 + 56);
            if (isfinite(out->x) && fabsf(out->x) < 1e6f) return true;
        }
    }
    return false;
}

/* ---------- tên xương -> bone_id ---------- */

static void lower_copy(char *dst, const char *src, int cap) {
    int i = 0;
    for (; src[i] && i < cap - 1; i++) dst[i] = (char)tolower((unsigned char)src[i]);
    dst[i] = 0;
}

static int side_of(const char *n) {
    if (strstr(n, "left") || strstr(n, " l ") || strstr(n, "_l_") ||
        strstr(n, "l_") == n || strstr(n, "bip001 l")) return -1;
    if (strstr(n, "right") || strstr(n, " r ") || strstr(n, "_r_") ||
        strstr(n, "r_") == n || strstr(n, "bip001 r")) return 1;
    return 0;
}

static int bone_from_name(const char *raw) {
    if (!raw || !raw[0]) return -1;
    char n[64];
    lower_copy(n, raw, sizeof(n));

    /* thứ tự: càng cụ thể càng kiểm tra trước */
    if (strstr(n, "upperchest") || strstr(n, "upper_chest") || strstr(n, "spine2"))
        return BONE_UPPER_CHEST;
    if (strstr(n, "head")) return BONE_HEAD;
    if (strstr(n, "neck")) return BONE_NECK;
    if (strstr(n, "chest") || strstr(n, "spine1")) return BONE_CHEST;
    if (strstr(n, "hips") || strstr(n, "pelvis")) return BONE_HIPS;
    if (strstr(n, "spine")) return BONE_SPINE;

    int side = side_of(n);

    if (strstr(n, "shoulder") || strstr(n, "clavicle"))
        return side < 0 ? BONE_L_SHOULDER : (side > 0 ? BONE_R_SHOULDER : -1);

    if (strstr(n, "forearm") || strstr(n, "lowerarm") || strstr(n, "lower_arm") ||
        strstr(n, "arm2") || strstr(n, "elbow"))
        return side < 0 ? BONE_L_LOWER_ARM : (side > 0 ? BONE_R_LOWER_ARM : -1);

    if (strstr(n, "upperarm") || strstr(n, "upper_arm") || strstr(n, "arm1") ||
        strstr(n, "arm"))
        return side < 0 ? BONE_L_UPPER_ARM : (side > 0 ? BONE_R_UPPER_ARM : -1);

    if (strstr(n, "hand") || strstr(n, "wrist"))
        return side < 0 ? BONE_L_HAND : (side > 0 ? BONE_R_HAND : -1);

    if (strstr(n, "thigh") || strstr(n, "upperleg") || strstr(n, "upper_leg") ||
        strstr(n, "upleg") || strstr(n, "leg1"))
        return side < 0 ? BONE_L_UPPER_LEG : (side > 0 ? BONE_R_UPPER_LEG : -1);

    if (strstr(n, "calf") || strstr(n, "lowerleg") || strstr(n, "lower_leg") ||
        strstr(n, "knee") || strstr(n, "leg2"))
        return side < 0 ? BONE_L_LOWER_LEG : (side > 0 ? BONE_R_LOWER_LEG : -1);

    if (strstr(n, "foot") || strstr(n, "ankle"))
        return side < 0 ? BONE_L_FOOT : (side > 0 ? BONE_R_FOOT : -1);

    return -1;
}

/* ---------- cache ---------- */

static bcache_t *cache_slot(void *ent, bool create) {
    for (int i = 0; i < ENT_MAX; i++) {
        if (g_bc[i].used && g_bc[i].ent == ent) return &g_bc[i];
    }
    if (!create) return NULL;
    for (int i = 0; i < ENT_MAX; i++) {
        if (!g_bc[i].used) {
            memset(&g_bc[i], 0, sizeof(g_bc[i]));
            g_bc[i].used = true;
            g_bc[i].ent = ent;
            g_diag.cache_slots++;
            return &g_bc[i];
        }
    }
    return NULL;
}

void bone_ios_forget(void *entity) {
    bcache_t *c = cache_slot(entity, false);
    if (c) {
        memset(c, 0, sizeof(*c));
        g_diag.cache_slots--;
    }
}

void bone_ios_clear_cache(void) {
    memset(g_bc, 0, sizeof(g_bc));
    g_diag.cache_slots = 0;
}

/* ---------- BFS tìm transform theo tên ---------- */

#define WALK_MAX 128

typedef struct {
    void *tf;
    char  name[40];
} named_tf_t;

static int walk_collect(void *root, named_tf_t *out, int cap, int max_depth) {
    if (!root || !out || cap <= 0) return 0;

    void *queue[WALK_MAX];
    int   qd[WALK_MAX];
    int   head = 0, tail = 0, n = 0;

    queue[tail] = root;
    qd[tail] = 0;
    tail++;

    while (head < tail && n < cap && tail < WALK_MAX) {
        void *tf = queue[head];
        int d = qd[head];
        head++;

        if (!il2_ptr_ok(tf)) continue;

        const char *nm = il2_obj_name(tf);
        strncpy(out[n].name, nm ? nm : "", sizeof(out[n].name) - 1);
        out[n].name[sizeof(out[n].name) - 1] = 0;
        out[n].tf = tf;
        n++;

        if (d >= max_depth) continue;

        int32_t cnt = 0;
        if (B.mChildCount && il2_call_i32(B.mChildCount, tf, &cnt) && cnt > 0 && cnt < 64) {
            for (int i = 0; i < cnt && tail < WALK_MAX; i++) {
                void *ch = il2_call_obj_1(B.mGetChild, tf, (void *)(intptr_t)i);
                if (!il2_ptr_ok(ch)) continue;
                queue[tail] = ch;
                qd[tail] = d + 1;
                tail++;
            }
        }
    }
    return n;
}

/* ---------- resolve bộ xương ---------- */

static void resolve_via_animator(void *animator, bcache_t *c) {
    if (!animator || !B.mGetBone) return;
    void *fp = il2_method_ptr(B.mGetBone);
    if (!fp) return;

    for (int i = 0; i < BONE_COUNT; i++) {
        void *tf = ((fn_get_bone)fp)(animator, k_human_bone[i], B.mGetBone);
        if (il2_ptr_ok(tf)) c->tf[i] = tf;
    }
}

static void resolve_via_names(void *root_tf, bcache_t *c) {
    if (!root_tf) return;

    named_tf_t list[WALK_MAX];
    int n = walk_collect(root_tf, list, WALK_MAX, 6);
    if (n <= 0) return;

    for (int i = 0; i < n; i++) {
        int b = bone_from_name(list[i].name);
        if (b < 0 || b >= BONE_COUNT) continue;
        if (!c->tf[b]) c->tf[b] = list[i].tf;
    }
}

static void ensure_resolved(void *ent, void *animator, void *root_tf, bcache_t *c, bool force) {
    double now = ffvn_now_s();

    bool missing = false;
    for (int i = 0; i < BONE_COUNT; i++) {
        if ((i == BONE_HEAD || i == BONE_NECK || i == BONE_HIPS) && !c->tf[i]) {
            missing = true;
            break;
        }
    }

    bool stale = (now - c->resolved_at) > 2.0;
    if (!force && !missing && !stale) return;

    /* giữ bản cũ để so, tránh mất hết khi resolve lỗi */
    void *keep[BONE_COUNT];
    memcpy(keep, c->tf, sizeof(keep));
    memset(c->tf, 0, sizeof(c->tf));

    resolve_via_animator(animator, c);

    /* nếu thiếu xương chính: dùng tên */
    if (!c->tf[BONE_HEAD] && root_tf) resolve_via_names(root_tf, c);

    /* giữ lại cái cũ nếu vẫn thiếu */
    for (int i = 0; i < BONE_COUNT; i++)
        if (!c->tf[i] && keep[i] && il2_ptr_ok(keep[i])) c->tf[i] = keep[i];

    c->resolved_at = now;
    c->resolved_frame = (uint32_t)ffvn_frame_id();
}

/* ---------- API chính ---------- */

static int read_impl(void *entity, void *animator, void *root_tf,
                     bone_state_t *out, uint32_t mask) {
    if (!out || !B.ok) return 0;

    bone_begin_frame(out);

    bcache_t *c = cache_slot(entity, true);
    if (!c) return 0;

    ensure_resolved(entity, animator, root_tf, c, false);

    int got = 0;
    for (int i = 0; i < BONE_COUNT; i++) {
        if (!(mask & (1u << (unsigned)i))) continue;
        void *tf = c->tf[i];
        if (!il2_ptr_ok(tf)) continue;

        v3_t p;
        if (bone_ios_tf_pos(tf, &p)) {
            bone_set(out, (bone_id)i, p);
            got++;
        }
    }

    /* nếu không đọc được xương nào: thử resolve lại ngay 1 lần */
    if (got == 0) {
        ensure_resolved(entity, animator, root_tf, c, true);
        for (int i = 0; i < BONE_COUNT; i++) {
            if (!(mask & (1u << (unsigned)i))) continue;
            if (!il2_ptr_ok(c->tf[i])) continue;
            v3_t p;
            if (bone_ios_tf_pos(c->tf[i], &p)) {
                bone_set(out, (bone_id)i, p);
                got++;
            }
        }
    }

    g_diag.last_bones = got;
    return got;
}

int bone_ios_read(void *entity, void *animator, void *root_tf,
                  bone_state_t *out, uint32_t mask) {
    return read_impl(entity, animator, root_tf, out, mask);
}

int bone_ios_read_full(void *entity, void *animator, void *root_tf, bone_state_t *out) {
    return read_impl(entity, animator, root_tf, out, BONE_MASK_FULL);
}
