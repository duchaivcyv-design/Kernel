// ============================================================
// krw.h - các backend kernel read/write
//   - libkrw : chuẩn chung của jailbreak (kread/kwrite/kbase)
//   - kfd    : libkfd (iOS 15-17, dùng cho thiết bị không có libkrw)
//   - user   : fallback, mọi thao tác kernel đều fail (không crash)
//
// Backend tự đăng ký bằng constructor; gọi krw_register_all() nếu cần chắc chắn.
// ============================================================
#pragma once

#include "kern.h"

#ifdef __cplusplus
extern "C" {
#endif

extern const kern_ops_t krw_backend_libkrw;
extern const kern_ops_t krw_backend_kfd;
extern const kern_ops_t krw_backend_user;

void krw_register_all(void);

/* backend_*.c báo trạng thái dò cho menu */
void krw_diag_set_libkrw(int found, int sym);
void krw_diag_set_kfd(int found, int sym);

/* trạng thái dò của từng backend (để menu hiển thị chẩn đoán) */
typedef struct {
    int libkrw_found;      /* tìm thấy dylib */
    int libkrw_sym;        /* đủ 3 symbol */
    int kfd_found;
    int kfd_sym;
    int user_active;
} krw_diag_t;

const krw_diag_t *krw_diag(void);

#ifdef __cplusplus
}
#endif
