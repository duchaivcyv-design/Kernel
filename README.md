# FFVN Menu v2

Menu cho **Free Fire VN** trên iOS 15+, dạng **Theos tweak** (dylib) — có lớp
kernel-assisted để ẩn dấu vết, đọc xương theo **từng frame** (nên ESP skeleton
bám đúng tư thế đang anim), và pipeline build ra `.deb` / `.dylib` / `.ipa`.

> Đọc `docs/08-LIMITS.md` trước khi tin bất kỳ ai nói "anti 100%".
> Phần client-side che được gần hết; phần **server-side behavioral**
> (hit-rate, prefire, K/D) thì không lớp client nào che được.

---

## 1. Có gì trong này

| Nhóm | Nội dung |
|---|---|
| `src/game/` | lõi thuần C: xương, anim, skeleton, aim solver, ESP, entity pool, weapon |
| `src/game/*.m` | cầu nối IL2CPP: đọc animator/transform, camera, entity list |
| `src/anti/` | chống phát hiện userland: sysctl, ptrace, fs, frida, csops, vm_region, thread |
| `src/kern/` | lớp kernel: libkrw/kfd, quét proc, sửa PTE, ẩn dylib, patch csflags |
| `src/input/` | bơm touch qua IOHID + quỹ đạo kéo kiểu người |
| `src/ui/` | menu UIKit tự vẽ + overlay ESP (CoreGraphics) |
| `tools/` | sinh `layout.h` từ `dump.cs`, sinh bảng chuỗi mã hoá, check project |
| `scripts/` | build, inject IPA, test local, đóng gói |
| `tests/` | 79 assert cho toàn bộ phần toán (chạy bằng gcc, không cần iOS) |

Số file: 124 (C/ObjC/script/doc), ~10.3k dòng C/ObjC. Phần lõi C **build + test
được trên Linux** trước khi đụng thiết bị.

---

## 2. Quick start

### Trên máy dev (Linux/macOS) — kiểm tra phần lõi

```bash
bash scripts/check_local.sh
# -> check cấu trúc + compile 42 file C + chạy 79 test + verify obf table
```

### Build tweak (macOS + Theos)

```bash
bash scripts/setup_theos.sh     # kiểm tra môi trường, in hướng dẫn cài
bash scripts/gen_all.sh         # sinh obf_table + layout.h (nếu có dump.cs)
bash scripts/build.sh           # -> packages/*.deb + out/FFVNMenu.dylib
```

### Ra IPA (máy chưa JB / TrollStore)

```bash
bash scripts/inject_ipa.sh FreeFireVN-decrypted.ipa out/FFVNMenu.dylib
```

IPA **phải đã decrypt**. App Store binary bị FairPlay, inject xong mở là crash.

### Không có Mac?

Dùng GitHub Actions: `.github/workflows/build.yml` build trên runner `macos-14`,
ra artifact `FFVNMenu.dylib` + `.deb`. Xem `docs/06-GITHUB-ACTIONS.md`.

---

## 3. Hai thứ bạn BẮT BUỘC phải điền

Không có cách nào bỏ qua — đây là lý do một project kiểu này "chạy được trên
máy tác giả" nhưng không chạy trên máy bạn:

### 3.1. `src/game/layout.h` — tên class/field

Sinh tự động từ `dump.cs` của **đúng version FF VN bạn chơi**:

```bash
il2cppdumper libil2cpp.so global-metadata.dat out/     # -> out/dump.cs
python3 tools/gen_layout.py out/dump.cs > src/game/layout.h
```

Tên sai → module đó tự tắt (`bones_ok = false`), menu vẫn chạy, không crash.
Chi tiết: `docs/02-BONES-ANIM.md`.

### 3.2. `ffvn.koff` — offset kernel

Đặt tại `/var/mobile/Library/Preferences/ffvn.koff` (mẫu: `tools/koff.sample`).
Không có file này → hạ xuống chế độ userland (mất lớp ẩn sâu, không panic).
Chi tiết + cách lấy offset: `docs/04-KERNEL.md`.

---

## 4. Kiến trúc một dòng

```
Tweak.xm  -> anti_early/install -> kern_boot_stealth
          -> chờ IL2CPP bind -> features thread (240Hz tick)
                 ├─ game_refresh   : entity + xương (mỗi frame)
                 ├─ game_aim_tick  : aim_choose -> aim_step -> touch/silent
                 └─ game_esp_render: bone -> screen -> overlay CG
```

---

## 5. Trạng thái build

| Phần | Trạng thái |
|---|---|
| Lõi C (bones/anim/aim/skeleton/touch path) | ✅ 79/79 test pass |
| Cấu trúc project (Makefile ↔ file, include) | ✅ check_project PASS |
| ObjC layer (IL2CPP, UI, overlay, HID) | ⚠️ cần macOS + SDK để compile thật |
| Kernel layer | ⚠️ cần thiết bị đã JB + offset đúng máy |

Trung thực: phần ObjC/kernel **chưa được compile trên máy iOS thật trong môi
trường này**. Code viết theo API thật (đã dẫn nguồn trong docs), nhưng lần build
đầu trên máy bạn sẽ cần sửa vài tên field/offset — đó là bản chất của loại tool
này, không phải "code lỗi".

---

## 6. Cấu trúc thư mục

```
ffvn-menu-v2/
├── Tweak.xm
├── Makefile
├── control, ffvnmenu.plist
├── src/
│   ├── common/   log, obfstr, obf_table, ringbuf, timing, types
│   ├── util/     vecmath, mat4, quat, smooth, config
│   ├── game/     bone, anim, skeleton, aim_solver, esp_draw, features,
│   │             entity, weapon  +  camera, il2cpp, bone_ios, anim_ios,
│   │             esp, aimbot, game_loop
│   ├── anti/     hook, anti_early/ptrace/sysctl/fs/frida/jb/csops/
│   │             integrity/memory/thread
│   ├── kern/     koff, koff_kv, kern, krw, backend_libkrw, backend_kfd,
│   │             kproc, pte, hide, csflag, vmfake, boot
│   ├── input/    touch_path, hid_event, touch
│   └── ui/       theme, widgets, menu, menu_root, menu_aim, menu_esp,
│                 menu_misc, overlay
├── tools/        gen_layout.py, gen_obfstr.py, check_project.py, koff.sample
├── scripts/      setup_theos, gen_all, build, inject_ipa, check_local, pack
├── tests/        test_core.c
└── docs/         01-ARCH .. 08-LIMITS
```

---

## 7. Ghi chú pháp lý / thực tế

Tool này sửa hành vi của một game online có anti-cheat. Việc dùng nó vi phạm
ToS của Garena và có thể dẫn tới ban tài khoản — kể cả khi bạn "chỉ test".
Đừng dùng trên tài khoản chính. Tác giả không chịu trách nhiệm cho hậu quả
phát sinh từ việc sử dụng.
