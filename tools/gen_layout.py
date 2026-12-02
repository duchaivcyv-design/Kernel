#!/usr/bin/env python3
# ============================================================
# gen_layout.py - sinh src/game/layout.h từ dump.cs (Il2CppDumper)
#
# Ý tưởng: code không hardcode offset field, chỉ dùng TÊN. Tên field mỗi
# bản game một khác (m_vPosition vs m_vecPosition vs _pos). Script này:
#   1. đọc dump.cs
#   2. với mỗi class quan tâm, tìm field khớp mẫu regex
#   3. xuất layout.h với các #define trỏ đúng tên tìm được
#
# Dùng:
#   python3 tools/gen_layout.py dump.cs            > src/game/layout.h
#   python3 tools/gen_layout.py dump.cs --report    # chỉ in báo cáo
#
# dump.cs lấy bằng: Il2CppDumper libil2cpp.so global-metadata.dat out/
# ============================================================
import argparse
import re
import sys

# class -> { macro: [regex ưu tiên 1, 2, 3...] }
WANTED = {
    "PlayerManager": {
        "FLD_LOCAL_PLAYER": [r"^m_LocalPlayer$", r"^localPlayer$", r"^_localPlayer$"],
    },
    "LocalPlayer": {
        "FLD_LP_TEAM":  [r"^m_iTeam$", r"^team$", r"^m_Team$"],
        "FLD_LP_HP":    [r"^m_iHP$", r"^hp$", r"^m_HP$"],
        "FLD_LP_DEAD":  [r"^m_bDead$", r"^isDead$", r"^m_Dead$"],
        "FLD_LP_POS":   [r"^m_vPosition$", r"^position$", r"^m_Position$"],
        "FLD_LP_ROT":   [r"^m_vRotation$", r"^rotation$"],
        "FLD_LP_AIMDIR":[r"^m_vAimDir$", r"^aimDir$", r"^m_AimDir$"],
    },
    "Entity": {
        "FLD_E_POS":    [r"^m_vPosition$", r"^position$", r"^m_Position$"],
        "FLD_E_HEAD":   [r"^m_vHeadPos$", r"^headPos$", r"^m_HeadPos$"],
        "FLD_E_HP":     [r"^m_iHP$", r"^hp$", r"^m_HP$"],
        "FLD_E_MAXHP":  [r"^m_iMaxHP$", r"^maxHp$", r"^m_MaxHP$"],
        "FLD_E_TEAM":   [r"^m_iTeam$", r"^team$"],
        "FLD_E_NAME":   [r"^m_strName$", r"^name$", r"^m_Name$"],
        "FLD_E_DEAD":   [r"^m_bDead$", r"^isDead$"],
        "FLD_E_VISIBLE":[r"^m_bVisible$", r"^isVisible$", r"^visible$"],
        "FLD_E_ANIMATOR_LIST": [r"^m_Animator$", r"^m_pAnimator$", r"^animator$"],
        "FLD_E_TRANSFORM_LIST": [r"^m_Transform$", r"^m_pTransform$", r"^transform$"],
    },
    "Animator": {
        "MTH_GET_BONE_TRANSFORM": [r"^GetBoneTransform$"],
    },
}

CLASS_RE = re.compile(r"^\s*(?:public|internal|private)?\s*(?:sealed\s+|abstract\s+)?class\s+(\w+)")
FIELD_RE = re.compile(r"^\s*(?:public|private|internal|protected)\s+[\w\.<>\[\], ]+\s+(\w+)\s*;")


def parse(path):
    classes = {}
    cur = None
    with open(path, "r", errors="ignore") as f:
        for line in f:
            m = CLASS_RE.match(line)
            if m:
                cur = m.group(1)
                classes.setdefault(cur, set())
                continue
            if cur:
                fm = FIELD_RE.match(line)
                if fm:
                    classes[cur].add(fm.group(1))
    return classes


def pick(fields, regexes):
    for rx in regexes:
        r = re.compile(rx)
        for name in sorted(fields):
            if r.match(name):
                return name
    return None


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("dump")
    ap.add_argument("--report", action="store_true")
    a = ap.parse_args()

    classes = parse(a.dump)
    if not classes:
        print("// dump.cs rỗng hoặc sai định dạng", file=sys.stderr)
        sys.exit(2)

    resolved = {}
    missing = []
    for cls, macros in WANTED.items():
        fields = classes.get(cls)
        if fields is None:
            missing.append(cls)
            continue
        resolved[cls] = {}
        for macro, regexes in macros.items():
            got = pick(fields, regexes)
            resolved[cls][macro] = got
            if got is None:
                missing.append(f"{cls}.{macro}")

    if a.report:
        for cls in WANTED:
            print(f"[{cls}]")
            if cls not in resolved:
                print("  -- class không có trong dump --")
                continue
            for macro, name in resolved[cls].items():
                print(f"  {macro:24s} -> {name or '???'}")
        if missing:
            print("\nMissing:", ", ".join(missing))
        return

    print("// ============================================================")
    print("// layout.h - sinh từ dump.cs (tools/gen_layout.py)")
    print(f"// nguồn: {a.dump}")
    print("//")
    print("// CHỈ GIỮ TÊN, KHÔNG GIỮ OFFSET -> đổi version game không cần build lại")
    print("// ============================================================")
    print("#pragma once")
    print()
    print('/* -------- namespace -------- */')
    print('#define NS_GAME        ""')
    print('#define NS_UNITY       "UnityEngine"')
    print('#define NS_COLLECTIONS "System.Collections.Generic"')
    print()

    def emit(macro, value, quote=True):
        if not value:
            # vẫn phải define (nếu không code không compile); chuỗi rỗng
            # làm il2_field_offset() trả 0 -> module đó tự tắt, không crash
            print(f'#define {macro:22s} ""   /* KHONG TIM THAY: sua tay */')
            return
        if quote:
            print(f'#define {macro:22s} "{value}"')
        else:
            print(f"#define {macro:22s} {value}")

    print("/* -------- player manager -------- */")
    emit("CLS_PLAYER_MANAGER", "PlayerManager")
    emit("MTH_GET_LOCAL_PLAYER", "GetLocalPlayer")
    emit("FLD_LOCAL_PLAYER", resolved.get("PlayerManager", {}).get("FLD_LOCAL_PLAYER"))
    print()

    print("/* -------- local player -------- */")
    emit("CLS_LOCAL_PLAYER", "LocalPlayer")
    for k in ("FLD_LP_TEAM", "FLD_LP_HP", "FLD_LP_DEAD", "FLD_LP_POS", "FLD_LP_ROT", "FLD_LP_AIMDIR"):
        emit(k, resolved.get("LocalPlayer", {}).get(k))
    print()

    print("/* -------- entity -------- */")
    emit("CLS_ENTITY_MANAGER", "EntityManager")
    emit("MTH_GET_ENTITY_LIST", "GetEntityList")
    emit("CLS_ENTITY", "Entity")
    for k in ("FLD_E_POS", "FLD_E_HEAD", "FLD_E_HP", "FLD_E_MAXHP", "FLD_E_TEAM",
              "FLD_E_NAME", "FLD_E_DEAD", "FLD_E_VISIBLE"):
        emit(k, resolved.get("Entity", {}).get(k))

    anim = resolved.get("Entity", {}).get("FLD_E_ANIMATOR_LIST")
    tf = resolved.get("Entity", {}).get("FLD_E_TRANSFORM_LIST")

    def emit_list(macro, first, fallbacks):
        parts = []
        if first:
            parts.append('"%s"' % first)
        parts += ['"%s"' % f for f in fallbacks]
        print("#define %-22s %s" % (macro, ", ".join(parts)))

    emit_list("FLD_E_ANIMATOR_LIST", anim, ["m_Animator", "m_pAnimator", "animator", "m_cAnimator"])
    emit_list("FLD_E_TRANSFORM_LIST", tf, ["m_Transform", "m_pTransform", "transform"])
    print()

    print("/* -------- unity -------- */")
    emit("CLS_ANIMATOR", "Animator")
    emit("MTH_GET_BONE_TRANSFORM", "GetBoneTransform")
    emit("CLS_TRANSFORM", "Transform")
    emit("MTH_GET_POSITION", "get_position")
    emit("MTH_GET_L2W", "get_localToWorldMatrix")
    emit("CLS_CAMERA", "Camera")
    emit("MTH_W2S", "WorldToScreenPoint")
    emit("MTH_GET_MAIN_CAMERA", "get_main")
    print()
    print("/* -------- weapon -------- */")
    emit("CLS_WEAPON", "Weapon")
    emit("FLD_W_RECOIL", "m_fRecoil")
    emit("FLD_W_SPREAD", "m_fSpread")
    emit("FLD_W_FIRERATE", "m_fFireRate")
    emit("FLD_W_AMMO", "m_iAmmo")
    emit("FLD_W_MAGSIZE", "m_iMagSize")
    emit("FLD_W_RELOADTIME", "m_fReloadTime")
    emit("FLD_LP_WEAPON", "m_pWeapon")

    if missing:
        print("\n/* ⚠️ thiếu: " + ", ".join(missing) + " */")


if __name__ == "__main__":
    main()
