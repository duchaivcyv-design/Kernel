// ============================================================
// entity.c
// ============================================================
#include "entity.h"

#include <string.h>

ent_pool_t g_pool;

void ent_pool_reset(ent_pool_t *p) {
    if (!p) return;
    memset(p, 0, sizeof(*p));
}

ent_t *ent_pool_alloc(ent_pool_t *p) {
    if (!p) return 0;
    for (int i = 0; i < ENT_MAX; i++) {
        if (p->items[i].obj == 0) {
            ent_t *e = &p->items[i];
            memset(e, 0, sizeof(*e));
            bone_reset(&e->bones);
            if (i + 1 > p->count) p->count = i + 1;
            return e;
        }
    }
    /* hết slot: trả slot "cũ nhất" (last_seen_frame nhỏ nhất) */
    ent_t *oldest = 0;
    uint32_t best = 0xFFFFFFFFu;
    for (int i = 0; i < ENT_MAX; i++) {
        if (p->items[i].is_local) continue;
        if (p->items[i].last_seen_frame < best) {
            best = p->items[i].last_seen_frame;
            oldest = &p->items[i];
        }
    }
    if (oldest) {
        memset(oldest, 0, sizeof(*oldest));
        bone_reset(&oldest->bones);
    }
    return oldest;
}

ent_t *ent_pool_find(ent_pool_t *p, void *obj) {
    if (!p || !obj) return 0;
    for (int i = 0; i < ENT_MAX; i++)
        if (p->items[i].obj == obj) return &p->items[i];
    return 0;
}

void ent_pool_gc(ent_pool_t *p, uint32_t frame, uint32_t max_age) {
    if (!p) return;
    for (int i = 0; i < ENT_MAX; i++) {
        ent_t *e = &p->items[i];
        if (!e->obj) continue;
        if (frame - e->last_seen_frame > max_age) {
            memset(e, 0, sizeof(*e));
            bone_reset(&e->bones);
        }
    }
    /* thu gọn count */
    int c = 0;
    for (int i = 0; i < ENT_MAX; i++)
        if (p->items[i].obj) c = i + 1;
    p->count = c;
}

static void swap_ent(ent_t *a, ent_t *b) {
    ent_t t = *a;
    *a = *b;
    *b = t;
}

int ent_pool_sort_by_dist(ent_pool_t *p) {
    if (!p) return 0;
    /* insertion sort: N <= 96, đủ nhanh, không cấp phát */
    int n = 0;
    for (int i = 0; i < ENT_MAX; i++)
        if (p->items[i].obj) n++;

    for (int i = 1; i < n; i++) {
        int j = i;
        while (j > 0 && p->items[j - 1].dist > p->items[j].dist) {
            swap_ent(&p->items[j - 1], &p->items[j]);
            j--;
        }
    }
    p->count = n;
    return n;
}
