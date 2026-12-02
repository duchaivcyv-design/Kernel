#!/usr/bin/env python3
# ============================================================
# check_project.py - kiểm tra cấu trúc project trước khi build
#
# Bắt các lỗi rất hay gặp khi project lớn:
#   1. Makefile liệt kê file không tồn tại  (build fail giữa chừng)
#   2. Có file .c/.m trong src nhưng QUÊN thêm vào Makefile (code chết)
#   3. #include "..." trỏ tới header không tồn tại
#   4. Header khai báo hàm mà không file nào định nghĩa (link fail)
#
# Dùng:
#   python3 tools/check_project.py
#   python3 tools/check_project.py --compile     # + gcc syntax check
# ============================================================
import argparse
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SKIP_DIRS = {".git", ".theos", "packages", "obj", "output", ".github", "tools", "tests"}


def read_makefile():
    path = os.path.join(ROOT, "Makefile")
    files = []
    for line in open(path):
        m = re.match(r"\s*FFVNMenu_FILES\s*\+?=\s*(.+?)\s*$", line)
        if m:
            for tok in m.group(1).split():
                files.append(tok)
    return files


def walk_sources():
    out = []
    for base, dirs, names in os.walk(ROOT):
        dirs[:] = [d for d in dirs if d not in SKIP_DIRS and not d.startswith(".")]
        for n in names:
            if n.endswith((".c", ".m", ".mm", ".xm")):
                rel = os.path.relpath(os.path.join(base, n), ROOT)
                out.append(rel)
    return out


def check_makefile():
    listed = set(read_makefile())
    missing = [f for f in listed if not os.path.exists(os.path.join(ROOT, f))]
    actual = set(walk_sources())
    orphans = sorted(actual - listed)

    print(f"[makefile] {len(listed)} file được khai báo")
    ok = True
    for f in missing:
        print(f"  MISSING  {f}")
        ok = False
    for f in orphans:
        # tests/tools không tính
        if f.startswith(("tests/", "tools/")):
            continue
        print(f"  ORPHAN   {f}  (có trong src nhưng không có trong Makefile)")
        ok = False
    return ok


INCLUDE_RE = re.compile(r'^\s*#\s*include\s*"([^"]+)"', re.M)


def check_includes():
    ok = True
    total = 0
    for base, dirs, names in os.walk(ROOT):
        dirs[:] = [d for d in dirs if d not in SKIP_DIRS and not d.startswith(".")]
        for n in names:
            if not n.endswith((".c", ".m", ".h", ".xm", ".mm")):
                continue
            p = os.path.join(base, n)
            txt = open(p, errors="ignore").read()
            for inc in INCLUDE_RE.findall(txt):
                total += 1
                cand = [
                    os.path.join(ROOT, "src", inc),
                    os.path.join(base, inc),
                    os.path.join(ROOT, inc),
                ]
                if not any(os.path.exists(c) for c in cand):
                    print(f"  BAD INCLUDE  {os.path.relpath(p, ROOT)} -> {inc}")
                    ok = False
    print(f"[include] {total} include đã kiểm tra")
    return ok


DECL_RE = re.compile(r"^[A-Za-z_][\w \*]*\b(\w+)\s*\([^;{]*\)\s*;", re.M)
DEF_RE = re.compile(r"^\w[\w \*]*\b(\w+)\s*\([^;]*\)\s*\{", re.M)


def check_symbols():
    """Header khai báo nhưng không có định nghĩa -> link fail trên thiết bị."""
    defs = set()
    for base, dirs, names in os.walk(os.path.join(ROOT, "src")):
        for n in names:
            if n.endswith((".c", ".m")):
                txt = open(os.path.join(base, n), errors="ignore").read()
                defs.update(DEF_RE.findall(txt))

    missing = []
    for base, dirs, names in os.walk(os.path.join(ROOT, "src")):
        for n in names:
            if not n.endswith(".h"):
                continue
            txt = open(os.path.join(base, n), errors="ignore").read()
            # chỉ xét dòng không phải static inline / comment
            for line in txt.splitlines():
                if "static inline" in line or line.strip().startswith("//"):
                    continue
                m = DECL_RE.match(line)
                if m and m.group(1) not in defs:
                    missing.append((os.path.relpath(os.path.join(base, n), ROOT), m.group(1)))

    # lọc hàm hệ thống / macro
    ignore = {"UIWindow", "void", "bool", "int", "float"}
    missing = [x for x in missing if x[1] not in ignore]
    print(f"[symbols] {len(missing)} khai báo chưa thấy định nghĩa")
    for h, sym in missing[:25]:
        print(f"  TODO  {h}: {sym}()")
    if len(missing) > 25:
        print(f"  ... và {len(missing) - 25} cái nữa")
    return True   # chỉ cảnh báo, không fail (có hàm hệ thống/ObjC)


def compile_check():
    """gcc syntax check các file thuần C (chạy được trên Linux)."""
    if not subprocess.run(["which", "gcc"], capture_output=True).returncode == 0:
        print("[compile] không có gcc, bỏ qua")
        return True

    inc = os.path.join(ROOT, "src")
    skip = {"src/anti/anti_jb.c"}   # vẫn compile được, giữ đây để dễ mở rộng
    ok = True
    n = 0
    for base, dirs, names in os.walk(os.path.join(ROOT, "src")):
        for name in names:
            if not name.endswith(".c"):
                continue
            rel = os.path.relpath(os.path.join(base, name), ROOT)
            if rel in skip:
                continue
            n += 1
            r = subprocess.run(
                ["gcc", "-std=gnu11", "-fsyntax-only", "-Isrc", "-Wall", "-Wextra",
                 "-Wno-unused-parameter", "-Wno-unused-function", rel],
                cwd=ROOT, capture_output=True, text=True)
            if r.returncode != 0:
                print(f"  COMPILE FAIL {rel}")
                print("   " + "\n   ".join(r.stderr.strip().splitlines()[:8]))
                ok = False
    print(f"[compile] {n} file C đã kiểm tra")
    return ok


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--compile", action="store_true")
    a = ap.parse_args()

    print("=== ffvn-menu-v2 check ===")
    ok = check_makefile()
    ok = check_includes() and ok
    check_symbols()
    if a.compile:
        ok = compile_check() and ok

    print("\n" + ("PASS" if ok else "FAIL"))
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
