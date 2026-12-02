#!/usr/bin/env python3
# ============================================================
# inject_ipa.py - nhúng tweak dylib vào IPA đã decrypt -> xuất IPA
#
#   python3 scripts/inject_ipa.py in.ipa out/FFVNMenu.dylib out.ipa
#
# Không cần insert_dylib / optool / lief. Script tự vá Mach-O ở mức byte:
#   - thêm load command LC_LOAD_DYLIB trỏ tới @executable_path/Frameworks/
#   - giữ nguyên toàn bộ byte còn lại của binary (không serialize lại file)
#   - hỗ trợ fat binary (arm64 + arm64e), patch từng slice
#   - ký lại bằng ldid (ad-hoc, giữ entitlements) hoặc codesign
#
# Yêu cầu: IPA ĐÃ DECRYPT (cryptid = 0). IPA App Store còn FairPlay -> mở app crash.
# ============================================================
from __future__ import annotations

import argparse
import os
import plistlib
import shutil
import struct
import subprocess
import sys
import tempfile
import zipfile

MH_MAGIC = 0xFEEDFACE
MH_MAGIC_64 = 0xFEEDFACF
FAT_MAGIC = 0xCAFEBABE
FAT_MAGIC_64 = 0xCAFEBABF

LC_SEGMENT = 0x1
LC_SEGMENT_64 = 0x19
LC_SYMTAB = 0x2
LC_LOAD_DYLIB = 0xC
LC_ID_DYLIB = 0xD
LC_LOAD_WEAK_DYLIB = 0x80000018
LC_REEXPORT_DYLIB = 0x8000001F
LC_LOAD_UPWARD_DYLIB = 0x80000023
LC_ENCRYPTION_INFO = 0x21
LC_ENCRYPTION_INFO_64 = 0x2C

DYLIB_KINDS = {
    LC_LOAD_DYLIB: "load",
    LC_LOAD_WEAK_DYLIB: "weak",
    LC_REEXPORT_DYLIB: "reexport",
    LC_LOAD_UPWARD_DYLIB: "upward",
    LC_ID_DYLIB: "id",
}

CPU_ARCH_ABI64 = 0x01000000
CPU_TYPE_ARM64 = 0x0100000C

DEFAULT_LIB_PATH = "@executable_path/Frameworks/FFVNMenu.dylib"


class InjectError(Exception):
    pass


def align8(v: int) -> int:
    return (v + 7) & ~7


def arch_name(cputype: int, cpusubtype: int) -> str:
    cpusubtype &= 0x00FFFFFF
    if cputype == CPU_TYPE_ARM64:
        return "arm64e" if cpusubtype == 2 else "arm64"
    if cputype == 0x01000007:
        return "x86_64"
    if cputype == 7:
        return "i386"
    if cputype == 12:
        return "arm"
    return "cpu0x%x/sub0x%x" % (cputype, cpusubtype)


def read_cstr(buf: bytes, start: int, limit: int) -> str:
    end = buf.find(b"\0", start, limit)
    if end < 0:
        end = limit
    return buf[start:end].decode("utf-8", "replace")


def scan_thin(buf: bytes) -> dict:
    """Đọc header + load command của 1 slice Mach-O 64-bit."""
    if len(buf) < 32:
        raise InjectError("file quá nhỏ, không phải Mach-O")
    magic = struct.unpack_from("<I", buf, 0)[0]
    if magic != MH_MAGIC_64:
        raise InjectError("không phải Mach-O 64-bit little-endian (magic=0x%08X)" % magic)

    cputype, cpusubtype, filetype, ncmds, sizeofcmds, flags, _res = struct.unpack_from(
        "<7I", buf, 4
    )
    info = {
        "cputype": cputype,
        "cpusubtype": cpusubtype,
        "filetype": filetype,
        "ncmds": ncmds,
        "sizeofcmds": sizeofcmds,
        "header_end": 32 + sizeofcmds,
        "cryptid": 0,
        "dylibs": [],
        "first_data": None,
        "free": 0,
    }

    if info["header_end"] > len(buf):
        raise InjectError("sizeofcmds vượt quá kích thước file (file hỏng?)")

    off = 32
    for _ in range(ncmds):
        if off + 8 > info["header_end"]:
            raise InjectError("load command vượt quá sizeofcmds")
        cmd, cmdsize = struct.unpack_from("<2I", buf, off)
        if cmdsize < 8 or off + cmdsize > info["header_end"]:
            raise InjectError("load command hỏng (cmd=0x%X size=%d)" % (cmd, cmdsize))

        if cmd in (LC_SEGMENT_64, LC_SEGMENT):
            if cmd == LC_SEGMENT_64:
                nsects = struct.unpack_from("<I", buf, off + 64)[0]
                s = off + 72
                for _s in range(nsects):
                    sec_off = struct.unpack_from("<I", buf, s + 48)[0]
                    if sec_off:
                        info["first_data"] = (
                            sec_off
                            if info["first_data"] is None
                            else min(info["first_data"], sec_off)
                        )
                    s += 80
            else:
                nsects = struct.unpack_from("<I", buf, off + 48)[0]
                s = off + 56
                for _s in range(nsects):
                    sec_off = struct.unpack_from("<I", buf, s + 40)[0]
                    if sec_off:
                        info["first_data"] = (
                            sec_off
                            if info["first_data"] is None
                            else min(info["first_data"], sec_off)
                        )
                    s += 68

        elif cmd in (LC_ENCRYPTION_INFO, LC_ENCRYPTION_INFO_64):
            info["cryptid"] = struct.unpack_from("<I", buf, off + 16)[0]

        elif cmd in DYLIB_KINDS:
            name_off = struct.unpack_from("<I", buf, off + 8)[0]
            name = read_cstr(buf, off + name_off, off + cmdsize)
            info["dylibs"].append((DYLIB_KINDS[cmd], name))

        elif cmd == LC_SYMTAB:
            symoff, _nsyms, stroff, _strsize = struct.unpack_from("<4I", buf, off + 8)
            for o in (symoff, stroff):
                if o:
                    info["first_data"] = o if info["first_data"] is None else min(info["first_data"], o)

        off += cmdsize

    if info["first_data"] is None:
        info["first_data"] = info["header_end"]
    info["free"] = info["first_data"] - info["header_end"]
    return info


def build_dylib_cmd(lib_path: str) -> bytes:
    name = lib_path.encode("utf-8")
    cmdsize = align8(24 + len(name) + 1)
    cmd = struct.pack("<6I", LC_LOAD_DYLIB, cmdsize, 24, 2, 0x10000, 0x10000)
    body = cmd + name + b"\0"
    return body + b"\0" * (cmdsize - len(body))


def patch_thin(buf: bytearray, lib_path: str, stats: dict) -> bool:
    """Thêm LC_LOAD_DYLIB vào 1 slice tại chỗ. Trả về True nếu có sửa."""
    info = scan_thin(bytes(buf))
    arch = arch_name(info["cputype"], info["cpusubtype"])

    if info["cryptid"] != 0:
        raise InjectError(
            "binary %s còn mã hoá FairPlay (cryptid=%d) -> IPA chưa decrypt, "
            "inject xong mở app sẽ crash" % (arch, info["cryptid"])
        )

    for kind, name in info["dylibs"]:
        if kind != "id" and name == lib_path:
            stats["already"].append(arch)
            return False

    cmd = build_dylib_cmd(lib_path)
    start = align8(info["header_end"])
    end = start + len(cmd)

    if end > info["first_data"]:
        raise InjectError(
            "header không đủ chỗ cho load command mới (cần %d byte, còn %d) — "
            "binary đã kín load command, gửi log để xử lý riêng"
            % (len(cmd), info["free"])
        )

    if start > info["header_end"]:
        buf[info["header_end"]:start] = b"\0" * (start - info["header_end"])
    buf[start:end] = cmd

    struct.pack_into("<I", buf, 16, info["ncmds"] + 1)          # ncmds
    struct.pack_into("<I", buf, 20, end - 32)                   # sizeofcmds

    stats["patched"].append(arch)
    return True


def patch_macho(path: str, lib_path: str, stats: dict) -> None:
    data = bytearray(open(path, "rb").read())
    if len(data) < 8:
        raise InjectError("%s: file rỗng" % path)

    magic_be = struct.unpack_from(">I", data, 0)[0]
    changed = False

    if magic_be in (FAT_MAGIC, FAT_MAGIC_64):
        nfat = struct.unpack_from(">I", data, 4)[0]
        if nfat == 0 or nfat > 32:
            raise InjectError("fat header lạ (nfat=%d)" % nfat)
        step = 20 if magic_be == FAT_MAGIC else 32
        for i in range(nfat):
            base = 8 + i * step
            if magic_be == FAT_MAGIC:
                _cpu, _sub, off, size, _al = struct.unpack_from(">5I", data, base)
            else:
                _cpu, _sub, off, size, _al, _r = struct.unpack_from(">2I4Q", data, base)
            if off + size > len(data):
                raise InjectError("fat arch %d vượt quá file" % i)
            slice_buf = bytearray(data[off : off + size])
            if patch_thin(slice_buf, lib_path, stats):
                data[off : off + size] = slice_buf
                changed = True
    else:
        if patch_thin(data, lib_path, stats):
            changed = True

    if changed:
        with open(path, "wb") as fh:
            fh.write(data)


def dylib_archs(path: str) -> list:
    data = open(path, "rb").read()
    if struct.unpack_from(">I", data, 0)[0] in (FAT_MAGIC, FAT_MAGIC_64):
        magic_be = struct.unpack_from(">I", data, 0)[0]
        nfat = struct.unpack_from(">I", data, 4)[0]
        step = 20 if magic_be == FAT_MAGIC else 32
        out = []
        for i in range(nfat):
            base = 8 + i * step
            cpu, sub = struct.unpack_from(">2I", data, base)
            out.append(arch_name(cpu, sub))
        return out
    info = scan_thin(data)
    return [arch_name(info["cputype"], info["cpusubtype"])]


def run(cmd: list, check: bool = True) -> subprocess.CompletedProcess:
    return subprocess.run(cmd, capture_output=True, check=check)


# ------------------------------------------------------------
# giải nén / đóng gói
# ------------------------------------------------------------
def extract_ipa(ipa: str, dest: str) -> None:
    if shutil.which("ditto"):
        run(["ditto", "-x", "-k", ipa, dest])
        return
    if shutil.which("unzip"):
        run(["unzip", "-qq", ipa, "-d", dest])
        return
    with zipfile.ZipFile(ipa) as zf:
        for info in zf.infolist():
            zf.extract(info, dest)
            mode = (info.external_attr >> 16) & 0o777
            if mode:
                p = os.path.join(dest, info.filename)
                if not os.path.islink(p):
                    os.chmod(p, mode)


def zip_dir(payload_parent: str, out_ipa: str) -> None:
    if os.path.exists(out_ipa):
        os.remove(out_ipa)
    if shutil.which("ditto"):
        # --norsrc/--noextattr: không sinh __MACOSX, không nhét xattr lạ vào IPA
        run(["ditto", "-c", "-k", "--norsrc", "--noextattr", "--keepParent", "Payload", out_ipa],
            check=False)
        if os.path.exists(out_ipa) and os.path.getsize(out_ipa) > 0:
            return
    cwd = os.getcwd()
    os.chdir(payload_parent)
    try:
        with zipfile.ZipFile(out_ipa, "w", zipfile.ZIP_DEFLATED, compresslevel=6) as zf:
            for root, dirs, files in os.walk("Payload"):
                for d in list(dirs):
                    p = os.path.join(root, d)
                    if os.path.islink(p):
                        zi = zipfile.ZipInfo(p)
                        zi.create_system = 3
                        zi.external_attr = (0o120777 << 16)
                        zf.writestr(zi, os.readlink(p))
                        dirs.remove(d)
                for f in files:
                    p = os.path.join(root, f)
                    zi = zipfile.ZipInfo.from_file(p, p)
                    zi.create_system = 3
                    mode = os.stat(p).st_mode & 0o777
                    zi.external_attr = (mode | 0o100000) << 16
                    with open(p, "rb") as fh:
                        zf.writestr(zi, fh.read(), zipfile.ZIP_DEFLATED, 6)
    finally:
        os.chdir(cwd)


# ------------------------------------------------------------
# ký
# ------------------------------------------------------------
def sign_all(app_dir: str, binary: str, dylib: str, sign_id: str) -> str:
    ldid = shutil.which("ldid")
    codesign = shutil.which("codesign")

    if sign_id:
        if not codesign:
            raise InjectError("cần codesign để ký bằng identity '%s'" % sign_id)
        run(["codesign", "-f", "-s", sign_id, dylib])
        run(["codesign", "-f", "-s", sign_id, "--preserve-metadata=entitlements,flags,runtime", binary],
            check=False)
        return "codesign -s %s" % sign_id

    if ldid:
        ent = os.path.join(os.path.dirname(app_dir), "entitlements.plist")
        got = False
        res = run([ldid, "-e", binary], check=False)
        if res.returncode == 0 and res.stdout.strip():
            with open(ent, "wb") as fh:
                fh.write(res.stdout)
            got = True
        run([ldid, "-S", dylib])
        if got:
            run([ldid, "-S" + ent, binary])
        else:
            run([ldid, "-S", binary])
        return "ldid -S (ad-hoc%s)" % (", giữ entitlements" if got else "")

    if codesign:
        run(["codesign", "-f", "-s", "-", dylib])
        run(["codesign", "-f", "-s", "-", "--preserve-metadata=entitlements,flags,runtime", binary],
            check=False)
        return "codesign -s - (ad-hoc)"

    raise InjectError("không có ldid/codesign -> không ký được (cài: brew install ldid)")


# ------------------------------------------------------------
def inject(ipa: str, dylib: str, out_ipa: str, lib_path: str, sign_id: str,
           no_sign: bool) -> int:
    if not os.path.isfile(ipa):
        raise InjectError("không thấy IPA: %s" % ipa)
    if not os.path.isfile(dylib):
        raise InjectError("không thấy dylib: %s" % dylib)

    work = tempfile.mkdtemp(prefix="ipainj.")
    try:
        print("=== giải nén IPA ===")
        extract_ipa(ipa, work)

        payload = os.path.join(work, "Payload")
        if not os.path.isdir(payload):
            raise InjectError("IPA không có thư mục Payload/")
        apps = sorted(d for d in os.listdir(payload) if d.endswith(".app"))
        if not apps:
            raise InjectError("Payload/ không có *.app")
        app_dir = os.path.join(payload, apps[0])
        print("  app: %s" % apps[0])

        plist_path = os.path.join(app_dir, "Info.plist")
        try:
            with open(plist_path, "rb") as fh:
                plist = plistlib.load(fh)
        except Exception:
            raise InjectError("không đọc được Info.plist của %s" % apps[0])

        exe = plist.get("CFBundleExecutable") or apps[0][:-4]
        binary = os.path.join(app_dir, exe)
        if not os.path.isfile(binary):
            raise InjectError("không thấy binary chính: %s" % exe)
        print("  bundle id: %s" % plist.get("CFBundleIdentifier", "?"))
        print("  binary   : %s" % exe)

        app_archs = dylib_archs(binary)
        lib_archs = dylib_archs(dylib)
        print("  arch app : %s" % ", ".join(app_archs))
        print("  arch hook: %s" % ", ".join(lib_archs))
        if not set(app_archs) & set(lib_archs):
            raise InjectError(
                "arch không khớp: app %s vs dylib %s -> phải build lại tweak đúng ARCHS"
                % (app_archs, lib_archs)
            )

        # copy dylib vào app
        fw = os.path.join(app_dir, "Frameworks")
        os.makedirs(fw, exist_ok=True)
        dst = os.path.join(fw, os.path.basename(dylib))
        shutil.copy2(dylib, dst)
        os.chmod(dst, 0o755)

        print("=== thêm LC_LOAD_DYLIB ===")
        stats = {"patched": [], "already": []}
        patch_macho(binary, lib_path, stats)
        if stats["already"] and not stats["patched"]:
            print("  đã có sẵn load command -> chỉ ký lại")
        else:
            print("  đã vá: %s" % ", ".join(stats["patched"]))

        if not no_sign:
            print("=== ký ===")
            how = sign_all(app_dir, binary, dst, sign_id)
            print("  %s" % how)
        else:
            print("=== bỏ qua ký (--no-sign) ===")

        # dọn rác macOS
        for root, dirs, files in os.walk(work):
            for d in list(dirs):
                if d == "__MACOSX":
                    shutil.rmtree(os.path.join(root, d), ignore_errors=True)
                    dirs.remove(d)
            for f in files:
                if f.startswith("._"):
                    os.remove(os.path.join(root, f))

        print("=== đóng gói IPA ===")
        zip_dir(work, out_ipa)
        size = os.path.getsize(out_ipa)
        print("\n=== xong ===")
        print("  %s (%.1f MB)" % (out_ipa, size / (1024.0 * 1024.0)))
        return 0
    finally:
        shutil.rmtree(work, ignore_errors=True)


def main() -> int:
    ap = argparse.ArgumentParser(description="Inject tweak dylib vào IPA đã decrypt")
    ap.add_argument("ipa", help="IPA gốc (đã decrypt)")
    ap.add_argument("dylib", help="FFVNMenu.dylib")
    ap.add_argument("out", nargs="?", help="IPA đầu ra")
    ap.add_argument("--lib-path", default=DEFAULT_LIB_PATH,
                    help="đường dẫn load command (mặc định %s)" % DEFAULT_LIB_PATH)
    ap.add_argument("--sign", default=os.environ.get("SIGN_ID", ""),
                    help="identity ký (bỏ trống = ad-hoc bằng ldid)")
    ap.add_argument("--no-sign", action="store_true", help="không ký (Sideloadly tự ký)")
    args = ap.parse_args()

    out = args.out
    if not out:
        base = os.path.basename(args.ipa)
        out = (base[:-4] if base.lower().endswith(".ipa") else base) + "-ffvn.ipa"

    try:
        return inject(args.ipa, args.dylib, out, args.lib_path, args.sign, args.no_sign)
    except InjectError as e:
        print("LỖI: %s" % e, file=sys.stderr)
        return 2
    except subprocess.CalledProcessError as e:
        cmd = " ".join(e.cmd) if isinstance(e.cmd, list) else str(e.cmd)
        err = (e.stderr or b"").decode("utf-8", "replace").strip()
        print("LỖI: lệnh thất bại: %s\n%s" % (cmd, err), file=sys.stderr)
        return 3


if __name__ == "__main__":
    sys.exit(main())
