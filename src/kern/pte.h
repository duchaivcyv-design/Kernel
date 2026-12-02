// ============================================================
// pte.h - ghi vào trang code r-x mà KHÔNG đổi protection
//
// Vì sao cần: để patch chính .text của menu (vá hook, vá chuỗi) ta phải
// ghi vào trang đã map PROT_READ|PROT_EXEC. Cách thường dùng là
// mach_vm_protect(...RW) -> memcpy -> protect(...RX), nhưng cửa sổ RW
// để lại dấu trong vm_region (anti-cheat quét được).
//
// Cách ở đây: sửa PTE (page table entry) của pmap cho trang đó:
//   1. tìm pte theo VA (3 cấp: tte -> ptd -> pte, shift = pte_shift)
//   2. lưu pte gốc
//   3. set AP bits cho phép ghi (hoặc clear PTE_PXN nếu cần exec)
//   4. memcpy qua VA (giờ đã ghi được, protection trong vm_map không đổi)
//   5. khôi phục pte + flush TLB (tlbi)
//
// iOS 15+ PPL: trang thuộc app/dylib của ta KHÔNG nằm trong PPL-protected
// range (chỉ __TEXT của kernel + shared cache mới bị), nên cách này dùng được.
// Nếu pmap offset chưa cấu hình -> pte_patch_rx() trả false và lớp caller
// tự fallback sang mprotect thường.
// ============================================================
#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Các bit PTE arm64 (đủ dùng cho mục đích này) */
#define PTE_VALID       (1ull << 0)
#define PTE_TYPE_MASK   (3ull << 0)
#define PTE_TYPE_PAGE   (3ull << 0)
#define PTE_ATTRINDX(n) ((uint64_t)(n) << 2)
#define PTE_NS          (1ull << 5)
#define PTE_AP_RW_EL0   (0ull << 6)   /* EL0 read/write */
#define PTE_AP_RO_EL0   (1ull << 7)   /* EL0 read-only (bit 7 = AP[2]) */
#define PTE_AP_MASK     (3ull << 6)
#define PTE_SH_INNER    (3ull << 8)
#define PTE_AF          (1ull << 10)
#define PTE_PXN         (1ull << 53)
#define PTE_UXN         (1ull << 54)

/* địa chỉ PTE cho VA; 0 nếu không tìm được (thiếu offset / VA không map) */
uint64_t pte_lookup(uint64_t va, bool *ok);

/* ghi bytes vào trang r-x (hoặc r--) mà không đổi vm_map protection */
bool pte_patch_rx(uint64_t va, const void *bytes, size_t len);

/* đổi quyền 1 vùng qua PTE: prot là tổ hợp VM_PROT_* (0x1 read, 0x2 write, 0x4 exec) */
bool pte_protect(uint64_t va, size_t len, int prot);

/* flush TLB cho 1 trang (gọi sau khi sửa PTE) */
void pte_flush(uint64_t va);

/* thống kê: số lần patch / số lần fail */
typedef struct { uint64_t patches; uint64_t fails; uint64_t flushes; } pte_stats_t;
const pte_stats_t *pte_stats(void);

#ifdef __cplusplus
}
#endif
