// ============================================================
// obf_table.h - bảng chuỗi đã mã hoá (sinh bởi tools/gen_obfstr.py)
//
// ⚠️ File này được gen lại mỗi build (scripts/gen_all.sh).
//    Bản mặc định dưới đây đủ để build khi chưa chạy script.
// ============================================================
#pragma once
#include <stdint.h>

#define OBF_KEY 0x5Au

typedef struct {
    const uint8_t *data;
    uint16_t       len;
} obf_blob_t;

/* id chuỗi dùng trong code */
enum {
    OBF_DYLIB_NAME = 0,
    OBF_MENU_TAG,
    OBF_SAFE_PATH,
    OBF_COUNT
};

#define OBF_BLOB_COUNT 3u

extern const obf_blob_t g_blobs[];
