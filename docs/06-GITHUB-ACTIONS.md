# 06 — Build bằng GitHub Actions

Không có Mac vẫn ra `.dylib` + `.deb` được: workflow trong repo chạy trên
runner `macos-14` (Xcode sẵn, cài Theos bằng script).

## 1. Đẩy repo lên

```bash
bash scripts/pack.sh          # -> dist/ffvn-menu-v2-src.zip (nếu muốn zip)
git init
git add .
git commit -m "ffvn menu v2"
git branch -M main
git remote add origin git@github.com:<user>/<repo>.git
git push -u origin main
```

`.gitignore` đã loại `.theos/`, `packages/`, `out/`, `dist/`, `*.dylib`,
`*.deb`, `*.ipa` — không đẩy binary lên repo.

## 2. Chạy

- Push lên `main` → tự chạy
- Hoặc **Actions → build → Run workflow**

Các bước trong `.github/workflows/build.yml`:

| Bước | Việc |
|---|---|
| Checkout | lấy code |
| Install deps | `ldid`, `xz`, `insert_dylib` |
| Install Theos | clone theos + tải SDK |
| Generate | `gen_obfstr.py` + `check_project.py` |
| Test C core | `check_local.sh --tests-only` (79 assert) |
| Build | `make package FINALPACKAGE=1` |
| Collect | copy `FFVNMenu.dylib` → `out/`, strip |
| Inject IPA | chỉ chạy nếu có secret `IPA_BASE64` |
| Upload | artifact `ffvn-menu-v2` (dylib + deb + ipa nếu có) |

## 3. Muốn ra luôn IPA

Thêm 2 secret (**Settings → Secrets and variables → Actions**):

| Secret | Giá trị |
|---|---|
| `IPA_BASE64` | `base64 -i FreeFireVN-decrypted.ipa \| pbcopy` rồi dán |
| `SIGN_ID` | tên identity ký; bỏ trống = ad-hoc `ldid` |

> `IPA_BASE64` sẽ nằm trong secret, không lộ ra log (GitHub che). Nhưng repo
> phải **private** nếu bạn không muốn ai fork rồi dùng IPA của bạn.
> File IPA 1-2GB → base64 ~1.4-2.7GB: vượt giới hạn secret (48KB), **không
> dùng cách này được** với IPA thật.

Cách đúng với IPA lớn: upload IPA lên GitHub Release (private repo), rồi sửa
workflow:

```yaml
- name: Download IPA
  env:
    GH_TOKEN: ${{ secrets.GITHUB_TOKEN }}
  run: gh release download ipa --pattern '*.ipa' -O /tmp/in.ipa
```

hoặc để workflow chỉ build dylib/deb, inject ở máy bạn (mục 4 docs/05).

## 4. Thời gian & giới hạn

| Việc | Thời gian |
|---|---|
| Cài Theos + SDK | 2-4 phút |
| Build tweak (clean) | 1-2 phút |
| Build lần sau (cache) | 40-60 giây |

- Runner macOS: 10× phút so với Linux (free tier 2000 phút → ~200 phút macOS/tháng)
- Artifact giữ 14 ngày
- Repo public → không giới hạn phút (nhưng ai cũng thấy code)

## 5. Nếu workflow fail

| Lỗi | Nguyên nhân |
|---|---|
| `THEOS not found` | bước Install Theos fail — xem log, thường do `git clone --depth 1` + submodule |
| `SDK not found` | tar SDK sai path; kiểm tra `ls $THEOS/sdks` |
| `clang: error: unknown argument '-fobjc-arc'` | build file `.c` bằng ObjC flag — kiểm tra Makefile tách `CFLAGS`/`CCFLAGS` |
| `ld: framework not found IOKit` | thiếu `FFVNMenu_PRIVATE_FRAMEWORKS = IOKit` |
| `insert_dylib: command not found` | brew formula đổi tên; build từ source hoặc bỏ bước inject |

## 6. Không muốn public code?

- Repo **private** + Actions vẫn chạy (tốn phút như trên)
- Hoặc chỉ commit phần `src/` bạn muốn chia sẻ, giữ `tools/` + `scripts/` local
