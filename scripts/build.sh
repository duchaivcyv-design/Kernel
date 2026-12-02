#!/usr/bin/env bash
# ============================================================
# build.sh - build tweak (macOS + Theos)
#
#   bash scripts/build.sh              # build + package (rootless deb)
#   bash scripts/build.sh --no-strip   # giữ symbol (debug trên máy)
#
# Kết quả:
#   packages/*.deb
#   out/FFVNMenu.dylib      (bản dylib để inject vào IPA)
# ============================================================
set -euo pipefail

cd "$(dirname "$0")/.."

STRIP=1
[ "${1:-}" = "--no-strip" ] && STRIP=0

if [ "$(uname -s)" != "Darwin" ]; then
  echo "build.sh cần macOS (theos + clang iOS SDK)."
  echo "Trên Linux: bash scripts/check_local.sh"
  exit 1
fi

if [ -z "${THEOS:-}" ]; then
  for p in "$HOME/theos" /opt/theos; do
    [ -d "$p" ] && export THEOS="$p" && break
  done
fi
[ -z "${THEOS:-}" ] && { echo "Thiếu THEOS. Chạy scripts/setup_theos.sh để xem hướng dẫn."; exit 1; }

echo "=== gen ==="
bash scripts/gen_all.sh

echo "=== check cấu trúc ==="
python3 tools/check_project.py

echo "=== test C core ==="
bash scripts/check_local.sh --tests-only

echo "=== make package ==="
export DEBUG=0
make clean >/dev/null 2>&1 || true
make package FINALPACKAGE=1 "$@"

mkdir -p out
DYLIB="$(find .theos/obj -name 'FFVNMenu.dylib' -type f | head -1 || true)"
if [ -z "$DYLIB" ]; then
  echo "Không tìm thấy FFVNMenu.dylib — build fail."
  exit 1
fi

cp "$DYLIB" out/FFVNMenu.dylib
if [ "$STRIP" = "1" ]; then
  if command -v llvm-strip >/dev/null 2>&1; then
    llvm-strip --strip-all out/FFVNMenu.dylib || true
  else
    strip -x out/FFVNMenu.dylib || true
  fi
fi

echo
echo "=== xong ==="
echo "  deb   : $(ls -t packages/*.deb 2>/dev/null | head -1 || echo '(không có)')"
echo "  dylib : out/FFVNMenu.dylib ($(wc -c < out/FFVNMenu.dylib) bytes)"
echo
echo "Bước tiếp: bash scripts/inject_ipa.sh <decrypted.ipa> out/FFVNMenu.dylib"
