// ============================================================
// test_core.c - test phần lõi thuần C (chạy được trên Linux/macOS)
//
// Mục đích: phần toán (xương, anim, aim, skeleton, touch path) phải
// đúng trước khi build lên thiết bị — vì trên máy thật debug rất chậm.
//
//   gcc -std=gnu11 -Isrc -O1 tests/test_core.c src/common/*.c src/util/*.c \
//       src/game/bone.c src/game/anim.c src/game/skeleton.c \
//       src/game/aim_solver.c src/game/esp_draw.c src/game/entity.c \
//       src/game/weapon.c src/input/touch_path.c -lm -o /tmp/test_core
//   /tmp/test_core
// ============================================================
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <assert.h>

#include "common/types.h"
#include "common/ringbuf.h"
#include "common/timing.h"
#include "util/vecmath.h"
#include "util/mat4.h"
#include "util/quat.h"
#include "util/smooth.h"
#include "util/config.h"
#include "game/bone.h"
#include "game/anim.h"
#include "game/skeleton.h"
#include "game/aim_solver.h"
#include "game/entity.h"
#include "game/weapon.h"
#include "input/touch_path.h"

static int g_pass = 0, g_fail = 0;

#define CHECK(cond, msg) do { \
    if (cond) { g_pass++; } \
    else { g_fail++; printf("FAIL: %s (line %d)\n", msg, __LINE__); } \
} while (0)

#define CHECK_NEAR(a, b, eps, msg) do { \
    float _a = (float)(a), _b = (float)(b); \
    if (fabsf(_a - _b) <= (eps)) { g_pass++; } \
    else { g_fail++; printf("FAIL: %s -> %.4f vs %.4f (line %d)\n", msg, _a, _b, __LINE__); } \
} while (0)

/* ---------- vec ---------- */
static void test_vec(void) {
    v3_t a = { 1, 2, 3 }, b = { 4, 5, 6 };
    CHECK_NEAR(v3_dot(a, b), 32.0f, 1e-4, "dot");
    v3_t c = v3_cross(a, b);
    CHECK_NEAR(c.x, -3.0f, 1e-4, "cross.x");
    CHECK_NEAR(c.y, 6.0f, 1e-4, "cross.y");
    CHECK_NEAR(c.z, -3.0f, 1e-4, "cross.z");
    CHECK_NEAR(v3_len(v3_make(3, 4, 0)), 5.0f, 1e-4, "len");
    v3_t n = v3_norm(v3_make(0, 0, 7));
    CHECK_NEAR(n.z, 1.0f, 1e-5, "norm");
    CHECK_NEAR(v3_dist(a, b), sqrtf(27.0f), 1e-4, "dist");
}

/* ---------- quat ---------- */
static void test_quat(void) {
    quat_t q = quat_from_euler(0, 90, 0);
    v3_t v = quat_rotate(q, v3_make(0, 0, 1));
    CHECK_NEAR(v.x, 1.0f, 1e-3, "rot y90 -> x");
    CHECK_NEAR(v.z, 0.0f, 1e-3, "rot y90 -> z 0");

    quat_t id = quat_identity();
    v3_t w = quat_rotate(id, v3_make(1, 2, 3));
    CHECK_NEAR(w.y, 2.0f, 1e-4, "identity rot");

    quat_t s = quat_slerp(id, q, 0.5f);
    CHECK_NEAR(quat_norm(s).w, cosf(0.7853981f * 0.5f) + 0.0f, 0.15, "slerp w");
}

/* ---------- mat4 ---------- */
static void test_mat(void) {
    m4_t m = m4_identity();
    v3_t p = m4_point(m, v3_make(1, 2, 3));
    CHECK_NEAR(p.z, 3.0f, 1e-5, "identity point");
    CHECK_NEAR(m4_pos(m).x, 0.0f, 1e-5, "identity pos");

    float q[4] = { 0, 0, 0, 1 };
    m4_t t = m4_from_trs(v3_make(5, 6, 7), q, v3_make(1, 1, 1));
    CHECK_NEAR(m4_pos(t).y, 6.0f, 1e-4, "trs pos");
}

/* ---------- ringbuf + bone ---------- */
static void test_bone(void) {
    bone_state_t b;
    bone_reset(&b);

    v3_t base = v3_make(0, 0, 0);
    for (int f = 0; f < 10; f++) {
        bone_begin_frame(&b);
        v3_t p = v3_make((float)f * 0.1f, 1.7f, 0.0f);
        bone_set(&b, BONE_HEAD, p);
        bone_set(&b, BONE_NECK, v3_make(p.x, 1.55f, 0));
        bone_set(&b, BONE_CHEST, v3_make(p.x, 1.35f, 0));
        bone_set(&b, BONE_SPINE, v3_make(p.x, 1.15f, 0));
        bone_set(&b, BONE_HIPS, v3_make(p.x, 1.0f, 0));
        bone_end_frame(&b, (float)f * 0.011f, 0.011f);
        base = p;
    }

    CHECK(bone_has(&b, BONE_HEAD), "head valid");
    CHECK(bone_resolved_count(&b) >= 5, "5 bones");
    CHECK(bone_anim_amount(&b) > 0.0f, "anim detected");

    /* vận tốc ~ 0.1m / 0.011s ~ 9 m/s */
    float sp = bone_speed(&b, BONE_HEAD);
    CHECK(sp > 1.0f, "head speed > 1");

    /* fallback: xoá chest -> phải trả về xương khác */
    bone_begin_frame(&b);
    bone_set(&b, BONE_HEAD, base);
    bone_end_frame(&b, 1.0f, 0.011f);
    bone_id fb = bone_fallback(&b, BONE_CHEST);
    CHECK(fb != BONE_CHEST || bone_has(&b, BONE_CHEST), "fallback returns existing or same");

    /* lead time: 100m, 600m/s -> ~0.16s */
    float lt = bone_lead_time(100.0f, 600.0f);
    CHECK(lt > 0.1f && lt < 0.25f, "lead time range");
}

/* ---------- anim ---------- */
static void test_anim(void) {
    bone_state_t b;
    bone_reset(&b);
    for (int f = 0; f < 6; f++) {
        bone_begin_frame(&b);
        float x = (float)f * 0.15f;
        bone_set(&b, BONE_HIPS,  v3_make(x, 1.0f, 0));
        bone_set(&b, BONE_SPINE, v3_make(x, 1.2f, 0));
        bone_set(&b, BONE_CHEST, v3_make(x, 1.35f, 0));
        bone_set(&b, BONE_NECK,  v3_make(x, 1.55f, 0));
        bone_set(&b, BONE_HEAD,  v3_make(x, 1.7f + (f % 2 ? 0.02f : -0.02f), 0));
        bone_end_frame(&b, (float)f * 0.011f, 0.011f);
    }
    anim_info_t ai;
    anim_analyze(&b, &ai);
    CHECK(ai.move_speed > 0.5f, "move speed");
    CHECK(ai.kind != ANIM_UNKNOWN || ai.moving, "anim kind");

    float m = anim_lead_mult(&b);
    CHECK(m >= 0.5f && m <= 3.0f, "lead mult range");
}

/* ---------- skeleton ---------- */
static int test_proj(void *ctx, v3_t w, v2_t *out) {
    (void)ctx;
    out->x = w.x * 10.0f + 100.0f;
    out->y = 200.0f - w.y * 10.0f;
    return 1;
}

static void test_skel(void) {
    bone_state_t b;
    bone_reset(&b);
    bone_begin_frame(&b);
    for (int i = 0; i < BONE_COUNT; i++) {
        bone_set(&b, (bone_id)i, v3_make((float)(i % 4), (float)(i / 4) * 0.2f, 0));
    }
    bone_end_frame(&b, 0.0f, 0.016f);

    seg2_t segs[SKEL_LINK_MAX];
    int n = skel_collect_2d(&b, test_proj, NULL, segs, SKEL_LINK_MAX, 7);
    CHECK(n > 0, "skeleton segments");

    v2_t mn, mx;
    int ok = skel_bounds_2d(&b, test_proj, NULL, &mn, &mx);
    CHECK(ok, "bounds");
    CHECK(mx.y > mn.y, "bounds height");

    v2_t head;
    CHECK(skel_bone_screen(&b, BONE_HEAD, test_proj, NULL, &head), "head screen");
    CHECK_NEAR(head.x, 100.0f + 1 * 10.0f, 1.0f, "head x");
}

/* ---------- config ---------- */
static void test_cfg(void) {
    cfg_t c;
    cfg_defaults(&c);
    cfg_clamp(&c);
    CHECK(c.aim_smooth >= 1.0f, "default smooth");
    CHECK(c.esp_max_dist > 0, "default esp dist");

    char buf[2048];
    int n = cfg_serialize(&c, buf, sizeof(buf));
    CHECK(n > 0, "serialize");

    cfg_t d;
    cfg_defaults(&d);
    d.aim_on = 2;
    int got = cfg_deserialize(&d, buf);
    CHECK(got > 0, "deserialize");
    CHECK(d.aim_fov == c.aim_fov, "roundtrip fov");

    const char *bn = cfg_bone_name(0);
    CHECK(bn && bn[0], "bone name");
}

/* ---------- aim solver ---------- */
static void test_aim(void) {
    cfg_t c;
    cfg_defaults(&c);
    c.aim_fov = 300;
    c.aim_smooth = 5;
    c.aim_max_step = 100;

    aim_state_t st;
    aim_state_reset(&st, 1234);

    v2_t cross = { 500, 500 };
    aim_cand_t cand[2];
    memset(cand, 0, sizeof(cand));
    cand[0].id = 1; cand[0].screen = v2_make(520, 505); cand[0].dist = 20;
    cand[0].visible = true; cand[0].team = 2;
    cand[1].id = 2; cand[1].screen = v2_make(700, 700); cand[1].dist = 40;
    cand[1].visible = true; cand[1].team = 2;

    int idx = aim_choose(cand, 2, cross, 1080, 1920, &c, &st, 10.0);
    CHECK(idx >= 0, "choose idx");
    CHECK(cand[idx].id == 1, "choose nearest to cross");

    /* reaction delay: vài tick đầu trả 0, sau đó mới kéo -> chạy 20 tick */
    float total = 0.0f, maxstep = 0.0f;
    for (int i = 0; i < 20; i++) {
        v2_t d = aim_step(&st, cross, &cand[idx], &c, 0.011f);
        float mag = sqrtf(d.x * d.x + d.y * d.y);
        total += mag;
        if (mag > maxstep) maxstep = mag;
    }
    CHECK(total > 1.0f, "step total non-zero");
    CHECK(maxstep <= c.aim_max_step * 1.5f + 2.0f, "step limited");

    /* candidate ngoài FOV -> rejected */
    aim_cand_t far;
    memset(&far, 0, sizeof(far));
    far.screen = v2_make(2000, 2000);
    far.dist = 50;
    CHECK(!aim_cand_ok(&far, cross, &c, c.aim_fov), "fov reject");
}

/* ---------- entity pool ---------- */
static void test_entity(void) {
    ent_pool_reset(&g_pool);
    ent_t *a = ent_pool_alloc(&g_pool);
    CHECK(a != NULL, "alloc a");
    a->obj = (void *)0x1000;
    a->dist = 30;
    ent_t *b = ent_pool_alloc(&g_pool);
    CHECK(b != NULL, "alloc b");
    b->obj = (void *)0x2000;
    b->dist = 10;

    ent_t *f = ent_pool_find(&g_pool, (void *)0x2000);
    CHECK(f == b, "find by obj");

    ent_pool_sort_by_dist(&g_pool);
    CHECK(g_pool.items[0].dist <= g_pool.items[1].dist, "sorted by dist");

    ent_pool_gc(&g_pool, 1000, 100);
    CHECK(ent_pool_find(&g_pool, (void *)0x1000) == NULL, "gc removes old");
}

/* ---------- weapon ---------- */
static void test_weapon(void) {
    cfg_t c;
    cfg_defaults(&c);
    c.no_recoil = 1;
    c.no_spread = 1;
    c.fast_fire = 1;
    c.fire_rate_mult = 1.5f;

    weapon_vals_t w = { 1.0f, 1.0f, 0.1f, 2.0f, 30, 30 };
    weapon_apply(&w, &c);
    CHECK_NEAR(w.recoil, 0.0f, 1e-5, "no recoil");
    CHECK_NEAR(w.spread, 0.0f, 1e-5, "no spread");
    CHECK(w.fire_rate < 0.1f, "faster fire");
    CHECK(weapon_any_on(&c), "weapon any on");
}

/* ---------- touch path ---------- */
static void test_touch_path(void) {
    touch_path_cfg_t cfg;
    touch_path_defaults(&cfg);

    v2_t from = { 500, 800 };
    v2_t delta = { 120, -60 };

    for (uint32_t seed = 1; seed <= 5; seed++) {
        touch_path_t p;
        touch_path_build_delta(&p, from, delta, 0.09f, seed, &cfg);
        CHECK(p.n >= 6, "path points");
        CHECK_NEAR(p.pts[0].p.x, from.x, 3.0f, "path start x");
        CHECK_NEAR(p.pts[p.n - 1].p.x, from.x + delta.x, 0.01f, "path end x");
        CHECK_NEAR(p.pts[p.n - 1].p.y, from.y + delta.y, 0.01f, "path end y");

        /* thời gian tăng dần */
        int mono = 1;
        for (int i = 1; i < p.n; i++)
            if (p.pts[i].t < p.pts[i - 1].t) mono = 0;
        CHECK(mono, "time monotonic");

        /* không phải đường thẳng tuyệt đối (có cong/jitter) */
        int off_line = 0;
        for (int i = 1; i < p.n - 1; i++) {
            float t = p.pts[i].t / p.duration;
            float lx = from.x + delta.x * t;
            if (fabsf(p.pts[i].p.x - lx) > 0.5f) off_line++;
        }
        CHECK(off_line > 0, "path not perfectly straight");
    }

    /* seed khác -> đường khác */
    touch_path_t a, b;
    touch_path_build_delta(&a, from, delta, 0.09f, 111, &cfg);
    touch_path_build_delta(&b, from, delta, 0.09f, 222, &cfg);
    CHECK(memcmp(&a.pts[2], &b.pts[2], sizeof(v2_t)) != 0, "seed changes path");
}

int main(void) {
    printf("ffvn core tests\n");
    test_vec();
    test_quat();
    test_mat();
    test_bone();
    test_anim();
    test_skel();
    test_cfg();
    test_aim();
    test_entity();
    test_weapon();
    test_touch_path();

    printf("\n%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
