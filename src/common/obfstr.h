// ============================================================
// obfstr.h - chuỗi mã hoá theo build. Không có plaintext trong binary.
//   - Sinh bảng bằng: python3 tools/gen_obfstr.py
//   - Nếu chưa sinh: OBF_* trả về chuỗi rỗng, code vẫn chạy
// ============================================================
#pragma once

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

// Trả về con trỏ tới buffer đã giải mã (cache trong RAM, ghi đè 0 khi wipe)
const char *obf_get(int id);

// Giải mã tạm vào buf (không cache) - dùng cho chuỗi dài
const char *obf_get_tmp(int id, char *buf, size_t cap);

// Xoá sạch cache (gọi khi đóng menu -> memory scanner không thấy chuỗi)
void obf_wipe(void);

// Số phần tử trong bảng (do obf_table.c cung cấp)
int obf_count(void);

#ifdef __cplusplus
}
#endif
