// ============================================================
// vmfake.h - che vùng nhớ của menu khỏi vm_region / vm_map walk
//
// Anti-cheat thường làm 3 việc:
//   1. dyld image list  -> thấy tên dylib lạ
//   2. vm_region_64     -> thấy vùng r-x không có path (anon executable)
//   3. vm_map_entry walk -> thấy entry của ta nằm ngoài dyld shared cache
//
// Ở đây:
//   - vmfake_scrub()      : đổi protection/maxprot của entry về "chỉ đọc + exec"
//                           và bỏ cờ copy/submap -> giống mapping của shared cache
//   - vmfake_hide_entry() : gộp entry của ta vào entry kế bên (start = prev->end)
//                           để vm_map walk không thấy vùng riêng
//   - vmfake_set_path()   : ghi đè path string (trong kernel) của vùng đó
// ============================================================
#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* tìm vm_map_entry chứa va. entry_out = địa chỉ entry trong kernel */
bool vm_find_entry(uint64_t va, uint64_t *entry_out);

/* đọc start/end của entry */
bool vm_entry_range(uint64_t entry, uint64_t *start, uint64_t *end);

/* làm entry trông như mapping của dyld shared cache */
bool vmfake_scrub(uint64_t va, size_t len);

/* ẩn hẳn entry: kéo start của entry lên bằng end của nó (vùng 0 byte) */
bool vmfake_hide_entry(uint64_t va);

/* ghi đè path (nếu entry có vnode/path) — fake_path tối đa 63 ký tự */
bool vmfake_set_path(uint64_t va, const char *fake_path);

/* số entry đã sửa */
int vmfake_count(void);

#ifdef __cplusplus
}
#endif
