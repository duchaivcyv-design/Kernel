#!/usr/bin/env bash
# ============================================================
# check_local.sh - test phần lõi trên máy dev (Linux/macOS)
#
#   bash scripts/check_local.sh              # cấu trúc + build + test
#   bash scripts/check_local.sh --tests-only  # chỉ chạy test C
#
# Không cần Theos, không cần iOS SDK: chỉ gcc + python3.
# ============================================================
set -euo pipefail

cd "$(dirname "$0")/.."

ONLY_TESTS=0
[ "${1:-}" = "--tests-only" ] && ONLY_TESTS=1

CC="${CC:-gcc}"
CFLAGS="-std=gnu11 -Isrc -O2 -Wall -Wextra -Wno-unused-parameter -Wno-unused-function -Wno-comment"

if [ "$ONLY_TESTS" = "0" ]; then
  echo "=== kiểm tra cấu trúc ==="
  python3 tools/check_project.py --compile
fi

echo
echo "=== build test core ==="
mkdir -p /tmp/ffvn-build
$CC $CFLAGS -o /tmp/ffvn-build/test_core \
  tests/test_core.c \
  src/common/log.c src/common/obfstr.c src/common/obf_table.c \
  src/common/ringbuf.c src/common/timing.c \
  src/util/vecmath.c src/util/mat4.c src/util/quat.c src/util/smooth.c src/util/config.c \
  src/game/bone.c src/game/anim.c src/game/skeleton.c \
  src/game/aim_solver.c src/game/esp_draw.c src/game/entity.c src/game/weapon.c \
  src/input/touch_path.c \
  -lm

echo
echo "=== chạy test ==="
/tmp/ffvn-build/test_core

echo
echo "=== obf check ==="
python3 tools/gen_obfstr.py --check

echo
echo "PASS — phần thuần C ổn. Build tweak thật: bash scripts/build.sh (macOS)"
