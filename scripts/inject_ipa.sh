#!/usr/bin/env bash
# ============================================================
# inject_ipa.sh - chèn tweak dylib vào IPA đã decrypt và ký lại
#
#   bash scripts/inject_ipa.sh <input.ipa> <tweak.dylib> [output.ipa]
#
# Yêu cầu:
#   - IPA ĐÃ DECRYPT (App Store binary bị FairPlay -> inject xong chạy là crash)
#   - insert_dylib HOẶC optool  (brew install insert_dylib)
#   - ldid (brew install ldid)  hoặc codesign + provisioning
#
# Ghi chú ký:
#   Mặc định dùng `ldid -S` (ad-hoc). Muốn cài bằng AltStore/Sideloadly thì
#   dùng --sign "<identity>" hoặc để Sideloadly tự ký lại sau khi inject.
# ============================================================
set -euo pipefail

IN="${1:-}"
DYLIB="${2:-}"
OUT="${3:-}"

if [ -z "$IN" ] || [ -z "$DYLIB" ]; then
  echo "usage: $0 <input.ipa> <tweak.dylib> [output.ipa]"
  exit 1
fi

[ -f "$IN" ]    || { echo "không thấy IPA: $IN"; exit 1; }
[ -f "$DYLIB" ] || { echo "không thấy dylib: $DYLIB"; exit 1; }

[ -z "$OUT" ] && OUT="$(basename "${IN%.ipa}")-injected.ipa"

WORK="$(mktemp -d /tmp/ipainj.XXXXXX)"
cleanup() { rm -rf "$WORK"; }
trap cleanup EXIT

echo "=== giải nén ==="
unzip -q "$IN" -d "$WORK"
APP="$(find "$WORK/Payload" -maxdepth 1 -name '*.app' -type d | head -1)"
[ -n "$APP" ] || { echo "IPA không có Payload/*.app"; exit 1; }
BIN="$(/usr/libexec/PlistBuddy -c 'Print :CFBundleExecutable' "$APP/Info.plist" 2>/dev/null || true)"
[ -z "$BIN" ] && BIN="$(basename "$APP" .app)"
echo "  app: $(basename "$APP")  bin: $BIN"

mkdir -p "$APP/Frameworks"
cp "$DYLIB" "$APP/Frameworks/FFVNMenu.dylib"
LOAD="@executable_path/Frameworks/FFVNMenu.dylib"

echo "=== thêm load command ==="
if command -v insert_dylib >/dev/null 2>&1; then
  cp "$APP/$BIN" "$APP/$BIN.orig"
  insert_dylib --inplace --strip-codesig --all-yes "$LOAD" "$APP/$BIN" >/dev/null
  rm -f "$APP/$BIN.orig"
elif command -v optool >/dev/null 2>&1; then
  optool install -c load -p "$LOAD" -t "$APP/$BIN" >/dev/null
else
  echo "Thiếu insert_dylib/optool:"; echo "  brew install insert_dylib"; exit 1
fi

echo "=== ký ==="
if [ -n "${SIGN_ID:-}" ]; then
  echo "  codesign: $SIGN_ID"
  # ký frameworks trước, app sau (thứ tự bắt buộc)
  codesign -f -s "$SIGN_ID" "$APP/Frameworks/FFVNMenu.dylib"
  find "$APP/Frameworks" -name '*.dylib' -exec codesign -f -s "$SIGN_ID" {} \; 2>/dev/null || true
  codesign -f -s "$SIGN_ID" --entitlements /dev/stdin "$APP" <<'ENT' 2>/dev/null || codesign -f -s "$SIGN_ID" "$APP"
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
  <key>platform-application</key><true/>
  <key>get-task-allow</key><true/>
</dict></plist>
ENT
elif command -v ldid >/dev/null 2>&1; then
  echo "  ldid -S (ad-hoc)"
  ldid -S "$APP/Frameworks/FFVNMenu.dylib"
  codesign -f -s - "$APP/Frameworks/FFVNMenu.dylib" 2>/dev/null || true
  ldid -S "$APP/$BIN"
else
  echo "Thiếu ldid/codesign — không ký được."; exit 1
fi

echo "=== nén lại ==="
rm -rf "$WORK/Payload/._"* 2>/dev/null || true
( cd "$WORK" && zip -qr "$OLDPWD/$OUT" Payload )

echo
echo "=== xong ==="
echo "  $OUT  ($(wc -c < "$OUT" | tr -d ' ') bytes)"
cat <<'EOF'

Cài đặt:
  - Máy đã JB: cài trực tiếp deb trong packages/ (khuyến nghị, không cần inject IPA)
  - Máy chưa JB nhưng có TrollStore: cài IPA bằng TrollStore (cần ký tự do)
  - Sideloadly/AltStore: mở IPA này, nhập Apple ID để ký lại (7 ngày)

Lưu ý: tweak này cần jailbreak (kernel layer + substrate). Trên máy không JB
nó vẫn chạy được phần userland nhưng mất lớp ẩn sâu.
EOF
