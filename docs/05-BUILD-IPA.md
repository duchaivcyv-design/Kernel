# 05 — Build & cài đặt

## 0. Chọn đường

| Máy | Đường | Lớp hoạt động |
|---|---|---|
| Đã JB (Dopamine/palera1n/Taurine) | cài `.deb` bằng Sileo/Zebra | đầy đủ (kể cả kernel nếu có offset) |
| Chưa JB, có TrollStore | inject IPA → cài bằng TrollStore | userland (không substrate) |
| Chưa JB, không TrollStore | Sideloadly/AltStore (ký 7 ngày) | userland, cần inject + ký |

Tweak này viết cho **Theos + substrate**. Trên TrollStore (không có substrate)
chỉ phần constructor + hook tự viết chạy được, `%hook` sẽ không hoạt động —
nhưng code này không dùng `%hook` cho logic chính (chỉ `%ctor`), nên vẫn chạy.

## 1. Build trên macOS

```bash
bash scripts/setup_theos.sh      # kiểm tra THEOS, ldid, insert_dylib
bash scripts/gen_all.sh          # obf_table + layout.h
bash scripts/check_local.sh      # test C (không cần SDK)
bash scripts/build.sh            # make package
```

Kết quả:

```
packages/com.zaka.ffvnmenu_2.0.0_iphoneos-arm64.deb
out/FFVNMenu.dylib
```

`build.sh` đã strip symbol (`llvm-strip --strip-all`) — bắt buộc, nếu không
`strings` đọc được tên hàm.

## 2. Cài bằng deb (máy đã JB)

```bash
# cách 1: Sileo mở file .deb (AirDrop/Filza)
# cách 2: ssh
scp packages/*.deb root@device:/var/mobile/
ssh root@device "dpkg -i /var/mobile/*.deb && killall -9 FreeFire || true"
```

Yêu cầu trong `control`:

```
Depends: mobilesubstrate, firmware (>= 15.0)
```

Rootless (`THEOS_PACKAGE_SCHEME = rootless`) → cài vào `/var/jb/...`.
Nếu máy bạn là rootful (unc0ver cũ), build lại:

```bash
make package THEOS_PACKAGE_SCHEME=
```

## 3. Inject vào IPA

```bash
bash scripts/inject_ipa.sh FreeFireVN-decrypted.ipa out/FFVNMenu.dylib out/FFVN.ipa
```

Script làm:

1. `unzip` IPA → `Payload/*.app`
2. copy dylib → `App.app/Frameworks/FFVNMenu.dylib`
3. `insert_dylib @executable_path/Frameworks/FFVNMenu.dylib` vào binary chính
4. ký: `ldid -S` (ad-hoc) hoặc `codesign -s "$SIGN_ID"`
5. `zip` lại

### IPA phải đã decrypt

App Store binary dùng FairPlay: phần `__TEXT` bị mã hoá theo máy. Inject xong
mở app sẽ **crash ngay** (`EXC_BAD_ACCESS` trong `dyld`), hoặc game báo lỗi
signature. Cách lấy bản decrypt:

- Dùng app decrypt trên máy đã JB (ví dụ `frida-ios-dump`, `bagbak`)
- Hoặc tải bản decrypted từ nguồn bạn tin (rủi ro: kèm malware)

Kiểm tra nhanh:

```bash
otool -l Payload/FreeFire.app/FreeFire | grep -A2 LC_ENCRYPTION_INFO
# cryptid 0 = đã decrypt, 1 = còn mã hoá
```

### Ký bằng tay (không dùng script)

```bash
unzip in.ipa -d work
APP=work/Payload/FreeFire.app
cp out/FFVNMenu.dylib "$APP/Frameworks/"
insert_dylib --inplace --strip-codesig --all-yes \
  @executable_path/Frameworks/FFVNMenu.dylib "$APP/FreeFire"
ldid -S "$APP/Frameworks/FFVNMenu.dylib"
ldid -S "$APP/FreeFire"
cd work && zip -qr ../out.ipa Payload
```

## 4. Cài IPA

| Cách | Ghi chú |
|---|---|
| TrollStore | cài trực tiếp, không hết hạn, cần CoreTrust bug (iOS ≤ 17.0) |
| Sideloadly | ký Apple ID, 7 ngày, cần bật Developer Mode |
| AltStore | như trên, tự refresh qua WiFi |

Với Sideloadly: **không cần** ký trong script — cứ để IPA chưa ký, Sideloadly
sẽ ký lại toàn bộ (kể cả dylib đã nhúng).

## 5. Build trên GitHub Actions (không có Mac)

Xem `docs/06-GITHUB-ACTIONS.md`. Tóm tắt: push repo → Actions → Run workflow →
tải artifact.

## 6. Checklist trước khi cài

- [ ] `layout.h` sinh từ đúng version FF VN
- [ ] `out/FFVNMenu.dylib` đã strip
- [ ] IPA đã decrypt (nếu inject)
- [ ] `ffvn.koff` đã copy (nếu muốn deep hide)
- [ ] Bundle ID trong `ffvnmenu.plist` khớp app bạn cài:
      `com.dts.freefireth` (global) / `com.dts.freefirevn` (VN) /
      `com.dts.freefiremax` (Max)
- [ ] Đã tắt "App Encryption"/FairPlay check nếu dùng TrollStore

## 7. Gỡ

```bash
# deb
dpkg -r com.zaka.ffvnmenu

# IPA: xoá app, cài lại bản gốc
```
