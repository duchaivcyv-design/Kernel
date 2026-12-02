#!/usr/bin/env python3
# ============================================================
# gen_obfstr.py - sinh src/common/obf_table.{h,c}
#
# Vì sao: chuỗi như "FFVNMenu" / "libmenu" nằm plaintext trong binary thì
# bất kỳ ai `strings libxyz.dylib` cũng thấy. Ở đây mã hoá từng ký tự:
#
#     c[i] = p[i] ^ ((KEY + i*31) & 0xFF)
#
# KEY random mỗi build -> cùng một chuỗi, hai build khác nhau sẽ có bytes
# khác nhau, nên signature scan theo bytes cũng vô hiệu.
#
# Dùng:
#   python3 tools/gen_obfstr.py                 # bộ mặc định
#   python3 tools/gen_obfstr.py --key 0x3C      # tự chọn key
#   python3 tools/gen_obfstr.py --check         # chỉ kiểm tra file hiện tại
# ============================================================
import argparse
import os
import random
import re
import sys

# Thứ tự PHẢI khớp enum trong obf_table.h
STRINGS = [
    "FFVNMenu",            # OBF_DYLIB_NAME
    "libmenu",             # OBF_MENU_TAG
    "com.apple.uikit",     # OBF_SAFE_PATH
]

HDR = "src/common/obf_table.h"
SRC = "src/common/obf_table.c"


def encode(s: str, key: int):
    return [ord(ch) ^ ((key + i * 31) & 0xFF) for i, ch in enumerate(s)]


def emit(key: int):
    h = [
        "// ============================================================",
        "// obf_table.h - bảng chuỗi đã mã hoá (sinh bởi tools/gen_obfstr.py)",
        "//",
        "// ⚠️ File này được gen lại mỗi build (scripts/gen_all.sh).",
        "//    Không sửa tay: lần build sau sẽ ghi đè.",
        "// ============================================================",
        "#pragma once",
        "#include <stdint.h>",
        "",
        f"#define OBF_KEY 0x{key:02X}u",
        "",
        "typedef struct {",
        "    const uint8_t *data;",
        "    uint16_t       len;",
        "} obf_blob_t;",
        "",
        "/* id chuỗi dùng trong code */",
        "enum {",
        f"    OBF_DYLIB_NAME = 0,",
        f"    OBF_MENU_TAG,",
        f"    OBF_SAFE_PATH,",
        f"    OBF_COUNT",
        "};",
        "",
        f"#define OBF_BLOB_COUNT {len(STRINGS)}u",
        "",
        "extern const obf_blob_t g_blobs[];",
        "",
    ]

    c = [
        "// ============================================================",
        "// obf_table.c - dữ liệu mã hoá (sinh tự động, đừng sửa tay)",
        f"// key = 0x{key:02X}, công thức: c[i] = p[i] ^ ((key + i*31) & 0xFF)",
        "// ============================================================",
        '#include "obf_table.h"',
        "",
    ]

    for idx, s in enumerate(STRINGS):
        b = encode(s, key)
        hexs = ", ".join(f"0x{x:02X}" for x in b)
        c.append(f"static const uint8_t blob_{idx}[] = {{ {hexs}, 0x00 }};  /* {s!r} */")

    c.append("")
    c.append("const obf_blob_t g_blobs[] = {")
    for idx, s in enumerate(STRINGS):
        c.append(f"    {{ blob_{idx}, {len(s)} }},")
    c.append("};")
    c.append("")

    return "\n".join(h), "\n".join(c)


def check():
    if not (os.path.exists(HDR) and os.path.exists(SRC)):
        print("MISSING: chưa có obf_table.{h,c}")
        return 1
    hs = open(HDR).read()
    cs = open(SRC).read()
    m = re.search(r"#define OBF_KEY 0x([0-9A-Fa-f]{2})u", hs)
    if not m:
        print("BAD: thiếu OBF_KEY")
        return 1
    key = int(m.group(1), 16)
    ok = 0
    for idx, s in enumerate(STRINGS):
        b = encode(s, key)
        hexs = ", ".join(f"0x{x:02X}" for x in b)
        if f"{{ {hexs}, 0x00 }}" in cs:
            ok += 1
        else:
            print(f"BAD: blob_{idx} không khớp key/chuỗi")
    print(f"obf: {ok}/{len(STRINGS)} blob đúng, key=0x{key:02X}")
    return 0 if ok == len(STRINGS) else 1


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--key", default=None, help="key dạng 0x?? (mặc định random)")
    ap.add_argument("--check", action="store_true")
    a = ap.parse_args()

    if a.check:
        sys.exit(check())

    key = int(a.key, 0) if a.key else random.randrange(1, 255)
    if not (1 <= key <= 255):
        print("key phải trong 1..255")
        sys.exit(1)

    h, c = emit(key)
    os.makedirs(os.path.dirname(HDR), exist_ok=True)
    open(HDR, "w").write(h)
    open(SRC, "w").write(c)
    print(f"wrote {HDR} + {SRC} (key=0x{key:02X})")


if __name__ == "__main__":
    main()
