// ============================================================
// game_loop.m - cầu nối giữa game (IL2CPP) và phần lõi thuần C
//
// Định nghĩa 6 hàm mà features.c cần:
//   game_bind_ready / game_refresh / game_aim_tick / game_esp_render /
//   game_config_load / game_config_save
//
// Nguyên tắc chịu lỗi:
//   - Mỗi field/method resolve theo TÊN (layout.h), không hardcode offset.
//   - Không resolve được -> module đó tắt (bones_ok=false), menu vẫn chạy.
//   - Mọi đọc object đều qua il2_get_* (có kiểm tra) trước khi dùng.
// ============================================================
#import <Foundation/Foundation.h>

#include <string.h>
#include <math.h>
#include <stdint.h>

#include "camera.h"
#include "aimbot.h"
#include "bone_ios.h"
#include "anim_ios.h"
#include "entity.h"
#include "esp.h"
#include "features.h"
#include "il2cpp.h"
#include "layout.h"

#include "common/log.h"
#include "common/timing.h"
#include "util/config.h"
#include "util/vecmath.h"
#include "ui/ui.h"
#include "kern/boot.h"
#include "anti/anti.h"

/* ---------- trạng thái bind ---------- */
static struct {
    bool          tried;
    bool          ok;
    il2_class_t   kPM, kEM, kEnt, kLP;
    il2_method_t  mGetLocal, mGetList;
    il2_fcache_t  fEntList, fEntCount;
    il2_fcache_t  fEPos, fEHead, fEHp, fEMaxHp, fETeam, fEDead, fEName;
    il2_fcache_t  fEAnim, fETf;
    il2_fcache_t  fLpTeam, fLpHp, fLpDead, fLpPos;
} G;

/* danh sách tên field có thể có (layout.h) */
static const char *kAnimNames[] = { FLD_E_ANIMATOR_LIST, NULL };
static const char *kTfNames[]   = { FLD_E_TRANSFORM_LIST, NULL };

/* ---------- tiện ích ---------- */

/* resolve lần lượt nhiều tên field, cache cái đầu tiên có */
static void resolve_any(il2_class_t k, const char *const *names, il2_fcache_t *out) {
    out->ok = 0;
    out->off = 0;
    if (!k || !names) return;
    for (int i = 0; names[i]; i++) {
        int off = il2_field_offset(k, names[i]);
        if (off > 0) { out->off = off; out->ok = 1; return; }
    }
}

/* đọc object field theo cache; trả NULL nếu cache không có */
static void *get_obj(void *obj, il2_fcache_t *c) {
    if (!obj || !c || !c->ok) return NULL;
    void *p = il2_get_obj(obj, c->off);
    return il2_ptr_ok(p) ? p : NULL;
}

static float get_f(void *obj, il2_fcache_t *c, float def) {
    if (!obj || !c || !c->ok) return def;
    return il2_get_float(obj, c->off);
}

static int32_t get_i(void *obj, il2_fcache_t *c, int32_t def) {
    if (!obj || !c || !c->ok) return def;
    return il2_get_i32(obj, c->off);
}

static bool get_b(void *obj, il2_fcache_t *c, bool def) {
    if (!obj || !c || !c->ok) return def;
    return il2_get_bool(obj, c->off);
}

static v3_t get_v3(void *obj, il2_fcache_t *c, v3_t def) {
    if (!obj || !c || !c->ok) return def;
    return il2_get_v3(obj, c->off);
}

/* ---------- bind ---------- */

static bool do_bind(void) {
    if (G.tried) return G.ok;
    G.tried = true;

    if (!il2_init() || !il2_ready()) {
        LOGI("glue: il2 chua san sang");
        return false;
    }

    G.kPM  = il2_class(NS_GAME, CLS_PLAYER_MANAGER);
    G.kEM  = il2_class(NS_GAME, CLS_ENTITY_MANAGER);
    G.kEnt = il2_class(NS_GAME, CLS_ENTITY);
    G.kLP  = il2_class(NS_GAME, CLS_LOCAL_PLAYER);

    if (G.kPM) G.mGetLocal = il2_method(G.kPM, MTH_GET_LOCAL_PLAYER, 0);
    if (G.kEM) G.mGetList  = il2_method(G.kEM, MTH_GET_ENTITY_LIST, 0);

    if (G.kEnt) {
        il2_cache_resolve(G.kEnt, FLD_E_POS,   &G.fEPos);
        il2_cache_resolve(G.kEnt, FLD_E_HEAD,  &G.fEHead);
        il2_cache_resolve(G.kEnt, FLD_E_HP,    &G.fEHp);
        il2_cache_resolve(G.kEnt, FLD_E_MAXHP, &G.fEMaxHp);
        il2_cache_resolve(G.kEnt, FLD_E_TEAM,  &G.fETeam);
        il2_cache_resolve(G.kEnt, FLD_E_DEAD,  &G.fEDead);
        il2_cache_resolve(G.kEnt, FLD_E_NAME,  &G.fEName);
        resolve_any(G.kEnt, kAnimNames, &G.fEAnim);
        resolve_any(G.kEnt, kTfNames,   &G.fETf);
    }

    if (G.kLP) {
        il2_cache_resolve(G.kLP, FLD_LP_TEAM, &G.fLpTeam);
        il2_cache_resolve(G.kLP, FLD_LP_HP,   &G.fLpHp);
        il2_cache_resolve(G.kLP, FLD_LP_DEAD, &G.fLpDead);
        il2_cache_resolve(G.kLP, FLD_LP_POS,  &G.fLpPos);
    }

    /* tối thiểu: có entity class + vị trí -> coi như bind được */
    G.ok = (G.kEnt != NULL) && G.fEPos.ok;

    LOGI("glue: bind %s (PM=%p EM=%p Ent=%p LP=%p pos=%d anim=%d tf=%d)",
         G.ok ? "OK" : "partial",
         (void *)G.kPM, (void *)G.kEM, (void *)G.kEnt, (void *)G.kLP,
         G.fEPos.ok, G.fEAnim.ok, G.fETf.ok);

    if (G.ok) {
        camera_init();
        bone_ios_init();
        anim_ios_init();
        esp_init();
        aim_init();
    }
    return G.ok;
}

int game_bind_ready(void) {
    return do_bind() ? 1 : 0;
}

/* ---------- đọc 1 entity ---------- */

static void read_entity(void *obj, uint32_t frame) {
    if (!il2_ptr_ok(obj)) return;

    ent_t *e = ent_pool_find(&g_pool, obj);
    if (!e) {
        if (g_pool.count >= ENT_MAX) return;
        e = ent_pool_alloc(&g_pool);
        if (!e) return;
        e->obj = obj;
        e->id  = (uint32_t)((uintptr_t)obj >> 4) & 0xFFFFFF;
    }

    e->pos   = get_v3(obj, &G.fEPos, e->pos);
    e->head  = get_v3(obj, &G.fEHead, e->head);
    e->hp    = get_f(obj, &G.fEHp, e->hp);
    e->maxhp = get_f(obj, &G.fEMaxHp, e->maxhp > 0 ? e->maxhp : 100.0f);
    e->team  = (int)get_i(obj, &G.fETeam, e->team);
    e->dead  = get_b(obj, &G.fEDead, e->dead);
    e->last_seen_frame = frame;

    void *animator = get_obj(obj, &G.fEAnim);
    void *root_tf  = get_obj(obj, &G.fETf);

    /* ---- xương: đọc mỗi frame để bám anim ---- */
    bool want_bones = (g_cfg.aim_on || g_cfg.esp_on || g_cfg.aim_pred);
    if (want_bones && (animator || root_tf)) {
        bone_begin_frame(&e->bones);

        uint32_t mask = BONE_MASK_CORE;
        if (g_cfg.esp_skel_all) mask = BONE_MASK_FULL;

        int n = bone_ios_read(obj, animator, root_tf, &e->bones, mask);
        bone_end_frame(&e->bones, (float)ffvn_now_s(), ffvn_dt());

        e->bones_ok = (n >= 3);
        if (e->bones_ok) {
            e->head = bone_pos(&e->bones, BONE_HEAD);
        }
    } else {
        e->bones_ok = false;
    }

    e->dist = v3_dist(e->pos, g_pool.local ? g_pool.local->pos : e->pos);
    e->visible = true;   /* nếu đọc được nameplate/raycast thì cập nhật ở đây */
}

/* ---------- refresh ---------- */

void game_refresh(void) {
    if (!do_bind()) return;

    uint32_t frame = ffvn_frame_tick();
    g_pool.frame = frame;

    /* ---- local player ---- */
    void *local = G.mGetLocal ? il2_call_obj(G.mGetLocal, NULL) : NULL;
    if (local && il2_ptr_ok(local)) {
        ent_t *lp = ent_pool_find(&g_pool, local);
        if (!lp) {
            lp = ent_pool_alloc(&g_pool);
            if (lp) { lp->obj = local; lp->is_local = true; lp->id = 1; }
        }
        if (lp) {
            lp->is_local = true;
            lp->pos  = get_v3(local, &G.fLpPos, lp->pos);
            lp->team = (int)get_i(local, &G.fLpTeam, lp->team);
            lp->hp   = get_f(local, &G.fLpHp, lp->hp);
            lp->dead = get_b(local, &G.fLpDead, false);
            lp->last_seen_frame = frame;
            g_pool.local = lp;
        }
    }

    /* ---- entity list ---- */
    void *list = G.mGetList ? il2_call_obj(G.mGetList, NULL) : NULL;
    if (!list) {
        /* Không có list: thử dùng mảng field trên EntityManager (nếu có) */
        if (!G.fEntList.ok && G.kEM) {
            il2_cache_resolve(G.kEM, FLD_ENT_LIST, &G.fEntList);
        }
        return;
    }

    /* List<T>: 0x10 = _items (Il2CppArray*), 0x18 = _size */
    void *arr  = il2_get_obj(list, 0x10);
    int32_t sz = il2_get_i32(list, 0x18);
    if (!il2_ptr_ok(arr) || sz <= 0 || sz > ENT_MAX * 2) return;

    /* Il2CppArray: elements bắt đầu ở 0x20 */
    for (int32_t i = 0; i < sz; i++) {
        void *obj = il2_get_obj(arr, 0x20 + i * 8);
        if (il2_ptr_ok(obj)) read_entity(obj, frame);
    }

    ent_pool_gc(&g_pool, frame, 240);
}

void game_aim_tick(void) {
    if (!do_bind()) return;
    aim_frame();
}

void game_esp_render(void) {
    if (!do_bind()) return;
    esp_frame();
}

/* ---------- config ---------- */

static NSString *const kCfgKey = @"ffv.general";

void game_config_load(void) {
    cfg_defaults(&g_cfg);

    NSString *s = [[NSUserDefaults standardUserDefaults] stringForKey:kCfgKey];
    if (!s) return;

    const char *utf8 = [s UTF8String];
    if (!utf8) return;

    if (cfg_deserialize(&g_cfg, utf8) > 0) {
        cfg_clamp(&g_cfg);
        LOGI("cfg: load ok");
    }
}

void game_config_save(void) {
    char buf[2048];
    int n = cfg_serialize(&g_cfg, buf, (int)sizeof(buf));
    if (n <= 0) return;

    NSString *s = [NSString stringWithUTF8String:buf];
    if (!s) return;
    [[NSUserDefaults standardUserDefaults] setObject:s forKey:kCfgKey];
    [[NSUserDefaults standardUserDefaults] synchronize];
}

/* ---------- tick phụ: UI + anti ---------- */

void game_ui_tick(void) {
    static double last = 0;
    double now = ffvn_now_s();
    if (now - last < 0.25) return;
    last = now;

    ui_tick();
    anti_tick();
}
