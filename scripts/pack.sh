#!/usr/bin/env bash
# ============================================================
# pack.sh - đóng gói source thành zip để đẩy lên GitHub
#
#   bash scripts/pack.sh            # -> dist/ffvn-menu-v2-src.zip
#   bash scripts/pack.sh --with-dump dump.cs
#
# Loại trừ: .git, .theos, packages, out, dist, obj, build
# ============================================================
set -euo pipefail

cd "$(dirname "$0")/.."

NAME="ffvn-menu-v2-src"
mkdir -p dist
OUT="dist/${NAME}.zip"
rm -f "$OUT"

EXTRA=()
if [ "${1:-}" = "--with-dump" ] && [ -n "${2:-}" ]; then
  EXTRA+=("$2")
fi

echo "=== đóng gói ==="
zip -qr "$OUT" . \
  -x "*/.git/*" \
  -x ".git/*" \
  -x "*/.theos/*" \
  -x ".theos/*" \
  -x "packages/*" \
  -x "out/*" \
  -x "dist/*" \
  -x "obj/*" \
  -x "build/*" \
  -x "*.o" \
  -x "*.d" \
  -x "*.dylib" \
  -x "*.deb" \
  -x "*.ipa" \
  -x "*/__pycache__/*" \
  -x "*.pyc" \
  -x ".DS_Store" \
  ${EXTRA[@]+"${EXTRA[@]}"}

echo "  $OUT  ($(wc -c < "$OUT" | tr -d ' ') bytes, $(unzip -l "$OUT" | tail -1 | awk '{print $2}') file)"
echo
echo "Push lên GitHub:"
echo "  git init && git add . && git commit -m 'ffvn menu v2'"
echo "  git remote add origin git@github.com:<user>/<repo>.git && git push -u origin main"
