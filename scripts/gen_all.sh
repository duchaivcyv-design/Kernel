#!/usr/bin/env bash
# ============================================================
# gen_all.sh - sinh lại các file generated trước khi build
#
#   src/common/obf_table.{h,c}   chuỗi mã hoá, key random mỗi lần chạy
#   src/game/layout.h            từ dump.cs (nếu có)
#
# Dùng:
#   bash scripts/gen_all.sh                 # random key + layout nếu có dump
#   bash scripts/gen_all.sh --no-obf        # giữ nguyên obf_table (debug)
#   bash scripts/gen_all.sh --dump path.cs  # chỉ định dump.cs
# ============================================================
set -euo pipefail

cd "$(dirname "$0")/.."

DO_OBF=1
DUMP=""
while [ $# -gt 0 ]; do
  case "$1" in
    --no-obf) DO_OBF=0 ;;
    --dump)   DUMP="$2"; shift ;;
    *) echo "unknown: $1"; exit 1 ;;
  esac
  shift
done

echo "=== gen_all ==="

if [ "$DO_OBF" = "1" ]; then
  python3 tools/gen_obfstr.py
else
  echo "obf: giữ nguyên (--no-obf)"
fi

if [ -z "$DUMP" ]; then
  for c in dump.cs tools/dump.cs build/dump.cs; do
    [ -f "$c" ] && DUMP="$c" && break
  done
fi

if [ -n "$DUMP" ] && [ -f "$DUMP" ]; then
  echo "layout: sinh từ $DUMP"
  python3 tools/gen_layout.py "$DUMP" --report | sed 's/^/  /'
  python3 tools/gen_layout.py "$DUMP" > src/game/layout.h
  echo "  -> src/game/layout.h"
else
  echo "layout: không có dump.cs, giữ nguyên src/game/layout.h"
  echo "        (lấy dump: Il2CppDumper libil2cpp.so global-metadata.dat out/)"
fi

echo "=== done ==="
