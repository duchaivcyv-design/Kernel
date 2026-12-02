#!/usr/bin/env bash
# ============================================================
# inject_ipa.sh - nhúng tweak dylib vào IPA đã decrypt -> xuất IPA
#
#   bash scripts/inject_ipa.sh <input.ipa> <FFVNMenu.dylib> [output.ipa]
#
# Chỉ là wrapper của scripts/inject_ipa.py (thuần python, không cần
# insert_dylib/optool). Ký ad-hoc bằng ldid, giữ entitlements gốc.
# Muốn ký bằng identity riêng:  SIGN_ID="Apple Development: ..." bash scripts/inject_ipa.sh ...
# ============================================================
set -euo pipefail

IN="${1:-}"
DYLIB="${2:-}"
OUT="${3:-}"

if [ -z "$IN" ] || [ -z "$DYLIB" ]; then
  echo "usage: $0 <input.ipa> <tweak.dylib> [output.ipa]"
  exit 1
fi

HERE="$(cd "$(dirname "$0")" && pwd)"

ARGS=("$IN" "$DYLIB")
[ -n "$OUT" ] && ARGS+=("$OUT")

exec python3 "$HERE/inject_ipa.py" "${ARGS[@]}"
