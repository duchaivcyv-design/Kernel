#!/usr/bin/env bash
# ============================================================
# setup_theos.sh - kiểm tra môi trường build (macOS / Linux)
#
# Không tự cài Theos (cần quyền + mạng), chỉ kiểm tra & in hướng dẫn
# đúng phiên bản. Chạy 1 lần trước khi build.
# ============================================================
set -euo pipefail

red()   { printf "\033[31m%s\033[0m\n" "$*"; }
green() { printf "\033[32m%s\033[0m\n" "$*"; }
warn()  { printf "\033[33m%s\033[0m\n" "$*"; }

echo "=== kiểm tra môi trường ==="

# ---- OS ----
uname_s="$(uname -s)"
if [ "$uname_s" = "Darwin" ]; then
  green "OS: macOS ($(sw_vers -productVersion 2>/dev/null || echo '?'))"
else
  warn "OS: $uname_s — build tweak cần macOS (theos dùng clang + SDK iOS)."
  warn "Trên Linux chỉ chạy được: bash scripts/check_local.sh (test phần C)."
fi

# ---- Theos ----
if [ -z "${THEOS:-}" ]; then
  if [ -d "$HOME/theos" ]; then
    export THEOS="$HOME/theos"
  elif [ -d "/opt/theos" ]; then
    export THEOS="/opt/theos"
  fi
fi

if [ -n "${THEOS:-}" ] && [ -d "$THEOS" ]; then
  green "THEOS: $THEOS"
  [ -f "$THEOS/makefiles/common.mk" ] && green "  common.mk: OK" || red "  common.mk: thiếu -> theos chưa cài đủ"
  [ -d "$THEOS/sdks" ] && green "  sdks: $(ls "$THEOS/sdks" | tr '\n' ' ')" || warn "  sdks: trống (cần iPhoneOS SDK)"
else
  red "THEOS: chưa có"
  cat <<'EOF'

Cài Theos (macOS):
  bash -c "$(curl -fsSL https://raw.githubusercontent.com/theos/theos/master/bin/install-theos)"

Sau đó export vào ~/.zshrc:
  export THEOS=$HOME/theos
  export PATH=$THEOS/bin:$PATH

Cần thêm (build arm64e + iOS 15 SDK):
  brew install ldid xz
  # SDK: tải iPhoneOS15.x.sdk hoặc dùng azule/xcode sdk

EOF
fi

# ---- công cụ phụ ----
echo "--- công cụ ---"
for t in make clang ldid zip unzip python3; do
  if command -v "$t" >/dev/null 2>&1; then
    green "  $t: $(command -v $t)"
  else
    warn "  $t: thiếu"
  fi
done

# inject dylib vào IPA
if command -v insert_dylib >/dev/null 2>&1; then
  green "  insert_dylib: OK"
elif command -v optool >/dev/null 2>&1; then
  green "  optool: OK"
else
  warn "  insert_dylib/optool: thiếu (bắt buộc để inject .dylib vào IPA)"
  echo "    brew install insert_dylib    # hoặc build từ github.com/tyilo/insert_dylib"
fi

# ---- python module ----
echo "--- python ---"
python3 - <<'PY'
import sys
print("  python:", sys.version.split()[0])
try:
    import zipfile  # noqa
    print("  zipfile: OK")
except Exception as e:
    print("  zipfile: FAIL", e)
PY

# ---- kết luận ----
echo
if [ "$uname_s" = "Darwin" ] && [ -n "${THEOS:-}" ] && [ -d "${THEOS:-}/x" ]; then
  green "Sẵn sàng: bash scripts/build.sh"
else
  warn "Chưa đủ điều kiện build trên máy này."
  warn "Trên Linux: bash scripts/check_local.sh  (test C core)"
  warn "Build thật: dùng GitHub Actions (xem docs/06-GITHUB-ACTIONS.md)"
fi
