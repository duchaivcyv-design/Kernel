# 07 — Troubleshoot

## A. Build

| Triệu chứng | Nguyên nhân | Cách sửa |
|---|---|---|
| `THEOS not found` | chưa export | `export THEOS=$HOME/theos; export PATH=$THEOS/bin:$PATH` |
| `SDK "iphoneos" cannot be located` | thiếu SDK | tải `theos/sdks` hoặc `xcode-select --install` |
| `fatal error: 'UIKit/UIKit.h' file not found` | build trên Linux | chỉ `check_local.sh` chạy được trên Linux |
| `undefined symbol _OBJC_CLASS_$_...` | thiếu framework | thêm vào `FFVNMenu_FRAMEWORKS` |
| `duplicate symbol _g_pool` | file .c include nhau | kiểm tra header có `#pragma once` |
| `layout.h: 'FLD_LP_ROT' undeclared` | dùng layout.h sinh từ dump thiếu field | `gen_layout.py` giờ luôn emit define (chuỗi rỗng) — regenerate |
| `make: *** [internal-package] Error 1` | thường do lỗi compile ở trên | đọc log từ dòng `error:` đầu tiên |

## B. Chạy trên máy

| Triệu chứng | Nguyên nhân | Cách sửa |
|---|---|---|
| App crash ngay khi mở | dylib inject vào IPA chưa decrypt (FairPlay) | dùng bản decrypted |
| App crash sau 1-2s | offset kernel sai → panic | xoá `ffvn.koff`, chạy lại (hạ userland) |
| Không có nút nổi | `%ctor` chạy nhưng chưa có keyWindow | đợi 2-5s; nếu vẫn không có xem log `tweak: ui ready` |
| Nút nổi có, menu trắng | `ui_build_*` throw | xem log; thường do `cfg_bone_name` nhận index ngoài range |
| Menu hiện nhưng aim không chạy | IL2CPP chưa bind | tab Hidden → Status: `binding` = chưa bind; xem `glue: bind ...` |
| ESP không vẽ | `camera_w2s` fail toàn bộ | bật "Projection: slow" trong tab Visual; nếu vẫn không, camera class sai tên |
| ESP box đúng, skeleton sai | sai `HumanBodyBones` map | sửa `k_human_bone[]` trong `bone_ios.m` |
| Aim giật | `aim_max_step` quá cao + jitter thấp | giảm Max step, tăng Smooth |
| Aim bám nhưng lệch đầu | lead sai / bullet speed sai | tắt "Lead target" để kiểm tra, rồi chỉnh Bullet speed |
| Touch không có tác dụng | IOHID client fail (iOS 17 hạn chế) | xem log `hid: init OK`; nếu fail → dùng Silent mode |

## C. Xương / layout

| Triệu chứng | Nghĩa | Sửa |
|---|---|---|
| `bone_resolved_count == 0` | không đọc được xương nào | `layout.h` sai tên `FLD_E_ANIMATOR_LIST` hoặc entity không có Animator |
| Chỉ đọc được 2-3 xương | chỉ fallback Transform, Animator fail | kiểm tra `GetBoneTransform` có tồn tại (một số bản FF dùng custom rig) |
| Xương lệch khi target chạy | dùng vị trí tĩnh thay vì anim | bật `esp_bone_anim` / kiểm tra `bone_end_frame` được gọi |
| Xương đúng nhưng ESP lệch theo camera | `camera_w2s` sai trục (Y lật) | kiểm tra `out->y = (0.5f - ndc_y*0.5f)` — Unity gốc dưới-trái |

Debug nhanh: bật log level 3 (`ffvn_log_set_level(3)` trong `anti_early()` khi
`DEBUG=1`), rồi xem Console:

```bash
idevicesyslog | grep -i ffvn
```

## D. Anti / kernel

| Triệu chứng | Nghĩa | Sửa |
|---|---|---|
| `koff: bang sai hinh dang` | file thiếu field / sai format | so với `tools/koff.sample` |
| `kproc: khong tim thay proc` | `proc_pid`/`proc_task` sai | sửa 2 offset đó trước |
| `koff: verify FAIL (task->proc khong khep vong)` | `task_proc` sai | sửa `task_proc` |
| `boot: buoc 2 fail (backend)` | không có libkrw/kfd | cài tweak libkrw, hoặc chấp nhận userland |
| `hide: chua co offset dyld_all_image_infos` | thiếu `dyld_infos` | thêm offset symbol (nếu muốn ẩn dylib) |
| Bật Deep xong app chậm | `anti_tick` chạy nhiều hook | giảm mức xuống 2 |
| Frida không kết nối được | anti_frida chặn chính nó | đặt mức 1 khi debug |

## E. Test trên máy dev

```bash
bash scripts/check_local.sh
# FAIL: ... -> đọc dòng fail, sửa, chạy lại (1 giây/vòng)
```

Nếu test pass mà trên máy lỗi → lỗi ở ObjC layer (IL2CPP/UI), không phải toán.

## F. Log

`log.c` mặc định tắt khi `DEBUG=0`. Bật tạm:

```c
// Tweak.xm %ctor
ffvn_log_set_level(3);
```

Hoặc build debug:

```bash
make package DEBUG=1
```

Nhớ tắt trước khi dùng thật: log chứa tên class/field, là dấu vết.
