#!/usr/bin/env bash
# ============================================================
# fetch_ipa.sh — tải IPA gốc (đã decrypt) từ link bất kỳ về runner
#
#   bash scripts/fetch_ipa.sh <url> <output.ipa> [github_token]
#
# Hỗ trợ:
#   - Google Drive (link chia sẻ /file/d/<id>/view)   -> gdown, fallback confirm form
#   - MediaFire                                       -> lấy link direct trong trang
#   - Dropbox (?dl=0 -> ?dl=1)
#   - GitHub Release asset (public: trực tiếp, private: cần token)
#   - Bất kỳ direct link nào curl tải được (kể cả link có ?token=...)
#
# Không hỗ trợ: Mega (link mã hoá), Fshare/Terabox (cần login) -> dùng link trực tiếp.
#
# Sau khi tải: kiểm tra magic ZIP, mở thử bằng zipfile, bắt buộc có Payload/*.app.
# Sai file (HTML trang login/confirm) -> báo lỗi rõ, không để inject bằng rác.
# ============================================================
set -euo pipefail

URL="${1:-}"
OUT="${2:-}"
GH_TOKEN="${3:-}"

die() { echo "LỖI: $*" >&2; exit 1; }

[ -n "$URL" ] || die "thiếu URL. Dùng: bash scripts/fetch_ipa.sh <url> <output.ipa>"
[ -n "$OUT" ] || die "thiếu đường dẫn output"
case "$OUT" in
  /*) ;;
  *) OUT="$PWD/$OUT" ;;
esac
mkdir -p "$(dirname "$OUT")"
rm -f "$OUT" "$OUT.part"

# --- chỗ trống: IPA FF ~1.5-3GB, giải nén + ký cần thêm ~2-3GB ---
AVAIL_KB=$(df -k "$(dirname "$OUT")" | awk 'NR==2 {print $4}')
if [ "${AVAIL_KB:-0}" -lt 6291456 ]; then
  die "runner chỉ còn $((AVAIL_KB/1024))MB trống, cần ≥6GB cho IPA + bước inject"
fi
echo "chỗ trống: $((AVAIL_KB/1024/1024))GB"

# --- curl có resume, tự thử lại ---
download() {
  local url="$1"; shift || true
  local tries=0 rc=0
  while [ "$tries" -lt 4 ]; do
    tries=$((tries + 1))
    echo "→ tải lần $tries: ${url:0:120}"
    if curl -fL --connect-timeout 30 --retry 2 --retry-delay 3 \
            --speed-time 300 --speed-limit 512 \
            -C - "$@" -o "$OUT.part" "$url"; then
      mv -f "$OUT.part" "$OUT"
      return 0
    else
      rc=$?
    fi
    # 33/36: server không nhận Range -> xoá phần dở rồi tải lại từ đầu
    if [ "$rc" = "33" ] || [ "$rc" = "36" ]; then rm -f "$OUT.part"; fi
    sleep 3
  done
  return 1
}

is_zip() { [ -f "$1" ] && [ "$(head -c 2 "$1" 2>/dev/null || true)" = "PK" ]; }

drive_id() {
  local u="$1"
  if [[ "$u" =~ /file/d/([A-Za-z0-9_-]{10,}) ]]; then echo "${BASH_REMATCH[1]}"; return 0; fi
  if [[ "$u" =~ [?\&]id=([A-Za-z0-9_-]{10,}) ]]; then echo "${BASH_REMATCH[1]}"; return 0; fi
  return 1
}

fetch_google_drive() {
  local id="$1"
  echo "Google Drive id=$id"

  # 1) gdown xử lý được confirm token + file lớn
  if ! python3 -c 'import gdown' >/dev/null 2>&1; then
    python3 -m pip install --quiet --disable-pip-version-check gdown >/dev/null 2>&1 || true
  fi
  if python3 -c 'import gdown' >/dev/null 2>&1; then
    if python3 -m gdown --fuzzy "https://drive.google.com/file/d/${id}/view" -O "$OUT" >/dev/null 2>&1 && is_zip "$OUT"; then
      return 0
    fi
    rm -f "$OUT"
    echo "gdown không xong, thử confirm form..."
  fi

  # 2) fallback: lấy cookie + confirm/uuid từ trang download
  local jar page query
  jar=$(mktemp)
  page=$(mktemp)
  curl -fsSL -c "$jar" -o "$page" "https://drive.usercontent.google.com/download?id=${id}&export=download" || true

  if is_zip "$page"; then
    mv -f "$page" "$OUT"; rm -f "$jar"; return 0
  fi

  query=$(python3 - "$page" <<'PY'
import re, sys, urllib.parse
html = open(sys.argv[1], "r", encoding="utf-8", errors="replace").read()
action = re.search(r'<form[^>]+action="([^"]+)"', html)
params = {m.group(1): m.group(2) for m in re.finditer(r'<input[^>]+name="([^"]+)"[^>]+value="([^"]*)"', html)}
if not params:
    m = re.search(r'confirm=([0-9A-Za-z_-]+)', html)
    if m:
        params = {"confirm": m.group(1)}
if "id" not in params:
    params["id"] = re.search(r'id=([A-Za-z0-9_-]+)', html).group(1) if re.search(r'id=([A-Za-z0-9_-]+)', html) else ""
url = (action.group(1) if action else "https://drive.usercontent.google.com/download") + "?" + urllib.parse.urlencode(params)
print(url)
PY
)
  rm -f "$page"

  if [ -n "$query" ] && download "$query" -b "$jar"; then
    rm -f "$jar"
    return 0
  fi
  rm -f "$jar"
  return 1
}

fetch_mediafire() {
  local page direct
  page=$(mktemp)
  curl -fsSL -o "$page" "$URL" || { rm -f "$page"; return 1; }
  direct=$(grep -oE 'https://download[0-9]*\.mediafire\.com/[^"'"'"' ]+' "$page" | head -1 || true)
  rm -f "$page"
  [ -n "$direct" ] || return 1
  echo "MediaFire direct link lấy được"
  download "$direct"
}

echo "== bắt đầu tải IPA gốc =="

if drive_id "$URL" >/dev/null 2>&1; then
  fetch_google_drive "$(drive_id "$URL")" || die "tải Google Drive thất bại. Kiểm tra file để chế độ 'Bất kỳ ai có link', hoặc dùng link trực tiếp khác."
elif [[ "$URL" == *"mega.nz"* ]] || [[ "$URL" == *"mega.co.nz"* ]]; then
  die "Mega là link mã hoá, curl/gdown không tải được. Upload IPA lên Google Drive (public) / GitHub Release / server của bạn rồi dùng link đó."
elif [[ "$URL" == *"mediafire.com"* ]]; then
  fetch_mediafire || die "MediaFire không trả link direct (file bị chặn/xoá). Dùng link khác."
elif [[ "$URL" == *"dropbox.com"* ]]; then
  dl_url=$(printf '%s' "$URL" | sed -e 's/[?&]dl=0/?dl=1/' -e 's/?dl=0/?dl=1/')
  if [[ "$dl_url" != *"dl=1"* ]]; then
    if [[ "$dl_url" == *"?"* ]]; then dl_url="${dl_url}&dl=1"; else dl_url="${dl_url}?dl=1"; fi
  fi
  download "$dl_url" || die "tải Dropbox thất bại"
elif [[ "$URL" == *"api.github.com"* ]] || [[ "$URL" == *"github.com"*"/releases/download/"* ]]; then
  if [ -n "$GH_TOKEN" ]; then
    download "$URL" -H "Authorization: Bearer $GH_TOKEN" -H "Accept: application/octet-stream" \
      || die "tải release asset thất bại (repo private cần token có quyền đọc repo)"
  else
    download "$URL" || die "tải GitHub release asset thất bại"
  fi
else
  download "$URL" || die "curl không tải được link này (404/403/hết hạn/redirect loop). Thử mở link bằng trình duyệt ẩn danh xem có tải được không."
fi

# --- kiểm tra file thật sự là IPA ---
is_zip "$OUT" || die "file tải về không phải IPA/ZIP (thường là trang HTML đăng nhập/confirm). Kích thước: $(wc -c < "$OUT" 2>/dev/null || echo 0) byte"
SIZE=$(wc -c < "$OUT" | tr -d ' ')
echo "đã tải: $((SIZE/1024/1024))MB"
if [ "$SIZE" -lt 10485760 ]; then
  die "IPA chỉ ${SIZE} byte — quá nhỏ, gần như chắc chắn không phải app thật"
fi

python3 - "$OUT" <<'PY'
import sys, zipfile
p = sys.argv[1]
try:
    z = zipfile.ZipFile(p)
except Exception as e:
    print("LỖI: không mở được IPA: %s" % e); sys.exit(1)
names = z.namelist()
apps = [n for n in names if n.startswith("Payload/") and n.endswith(".app/")]
if not apps:
    print("LỖI: IPA không có Payload/*.app — file tải về không phải app iOS"); sys.exit(1)
if "Payload/" not in names[0] and not any(n.startswith("Payload/") for n in names):
    print("LỖI: cấu trúc IPA sai (thiếu thư mục Payload/)"); sys.exit(1)
print("IPA hợp lệ: %s (%d entry)" % (apps[0], len(names)))
PY

echo "== OK: $OUT ($((SIZE/1024/1024))MB) =="
