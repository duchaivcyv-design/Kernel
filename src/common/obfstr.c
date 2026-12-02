// ============================================================
// obfstr.c - runtime decode cho bảng sinh bởi tools/gen_obfstr.py
//
// Thuật toán (phải khớp gen_obfstr.py):
//   c[i] = p[i] ^ ((key + i*31) & 0xFF)
// key khác nhau mỗi build (script sinh random), seed ghi trong obf_table.h
// ============================================================
#include "obfstr.h"
#include "obf_table.h"

#include <string.h>

#define OBF_CACHE_MAX 64
#define OBF_STR_MAX   192

static char  g_cache[OBF_CACHE_MAX][OBF_STR_MAX];
static uint8_t g_have[OBF_CACHE_MAX];

static void decode(const obf_blob_t *b, char *out, size_t cap) {
    if (!b || !b->data || cap == 0) { if (cap) out[0] = 0; return; }
    size_t n = b->len;
    if (n >= cap) n = cap - 1;
    for (size_t i = 0; i < n; i++) {
        uint8_t k = (uint8_t)((OBF_KEY + (uint32_t)i * 31u) & 0xFFu);
        out[i] = (char)(b->data[i] ^ k);
    }
    out[n] = 0;
}

int obf_count(void) {
#ifdef OBF_BLOB_COUNT
    return (int)OBF_BLOB_COUNT;
#else
    return 0;
#endif
}

static const obf_blob_t *blob_of(int id) {
    if (id < 0) return NULL;
    int n = obf_count();
    if (id >= n) return NULL;
    return &g_blobs[id];
}

const char *obf_get(int id) {
    if (id < 0 || id >= OBF_CACHE_MAX) {
        // id lớn hơn cache: dùng buffer tĩnh cuối
        static char tail[OBF_STR_MAX];
        decode(blob_of(id), tail, sizeof(tail));
        return tail;
    }
    if (!g_have[id]) {
        decode(blob_of(id), g_cache[id], OBF_STR_MAX);
        g_have[id] = 1;
    }
    return g_cache[id];
}

const char *obf_get_tmp(int id, char *buf, size_t cap) {
    decode(blob_of(id), buf, cap);
    return buf;
}

void obf_wipe(void) {
    memset(g_cache, 0, sizeof(g_cache));
    memset(g_have, 0, sizeof(g_have));
}
