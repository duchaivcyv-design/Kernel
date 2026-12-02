// ============================================================
// layout.h - bảng class/field của Free Fire VN
//
// CHỈ GIỮ TÊN, KHÔNG GIỮ OFFSET  ->  đổi version game không cần build lại.
// Sinh lại từ dump.cs:  python3 tools/gen_layout.py dump.cs > src/game/layout.h
//
// ⚠️ Tên class/field phải khớp đúng version FF VN bạn chơi.
//    Nếu sai tên: module tương ứng tự tắt (bones_ok = false), menu vẫn chạy,
//    không crash. Xem docs/02-BONES-ANIM.md mục "kiểm tra tên".
// ============================================================
#pragma once

/* -------- namespace -------- */
#define NS_GAME        ""
#define NS_UNITY       "UnityEngine"
#define NS_COLLECTIONS "System.Collections.Generic"

/* -------- manager / local player -------- */
#define CLS_PLAYER_MANAGER     "PlayerManager"
#define FLD_LOCAL_PLAYER       "m_LocalPlayer"
#define MTH_GET_LOCAL_PLAYER   "GetLocalPlayer"

#define CLS_LOCAL_PLAYER       "LocalPlayer"
#define FLD_LP_TEAM            "m_iTeam"
#define FLD_LP_HP              "m_iHP"
#define FLD_LP_DEAD            "m_bDead"
#define FLD_LP_POS             "m_vPosition"
#define FLD_LP_ROT             "m_vRotation"
#define FLD_LP_AIMDIR          "m_vAimDir"

/* -------- entity -------- */
#define CLS_ENTITY_MANAGER     "EntityManager"
#define MTH_GET_ENTITY_LIST    "GetEntityList"
#define FLD_ENT_LIST           "m_Entities"
#define FLD_ENT_COUNT          "m_iCount"
#define CLS_ENTITY             "Entity"
#define FLD_E_POS              "m_vPosition"
#define FLD_E_HEAD             "m_vHeadPos"
#define FLD_E_HP               "m_iHP"
#define FLD_E_MAXHP            "m_iMaxHP"
#define FLD_E_TEAM             "m_iTeam"
#define FLD_E_NAME             "m_strName"
#define FLD_E_DEAD             "m_bDead"
#define FLD_E_VISIBLE          "m_bVisible"

/* -------- animator / transform (đọc xương) -------- */
#define CLS_ANIMATOR           "Animator"
#define MTH_GET_BONE_TRANSFORM "GetBoneTransform"
#define MTH_ANIM_IS_HUMAN      "get_isHuman"
#define MTH_ANIM_SPEED         "get_speed"

#define CLS_TRANSFORM          "Transform"
#define MTH_GET_POSITION       "get_position"
#define MTH_GET_L2W            "get_localToWorldMatrix"
#define MTH_TRANSFORM_CHILD    "GetChild"
#define MTH_TRANSFORM_COUNT    "get_childCount"
#define CLS_COMPONENT          "Component"
#define MTH_GET_TRANSFORM      "get_transform"
#define CLS_GAMEOBJECT         "GameObject"
#define MTH_GET_NAME           "get_name"

/* field Animator trên entity (mỗi bản FF một tên, thử lần lượt) */
#define FLD_E_ANIMATOR_LIST    "m_Animator", "m_pAnimator", "animator", "m_cAnimator"
/* field Transform gốc (fallback khi không có Animator) */
#define FLD_E_TRANSFORM_LIST   "m_Transform", "m_pTransform", "transform"

/* -------- camera -------- */
#define CLS_CAMERA             "Camera"
#define MTH_W2S                "WorldToScreenPoint"
#define MTH_GET_MAIN_CAMERA    "get_main"

/* -------- weapon -------- */
#define CLS_WEAPON             "Weapon"
#define FLD_W_RECOIL           "m_fRecoil"
#define FLD_W_SPREAD           "m_fSpread"
#define FLD_W_FIRERATE         "m_fFireRate"
#define FLD_W_AMMO             "m_iAmmo"
#define FLD_W_MAGSIZE          "m_iMagSize"
#define FLD_W_RELOADTIME       "m_fReloadTime"
#define FLD_LP_WEAPON          "m_pWeapon"

/* -------- movement -------- */
#define CLS_MOVE               "PlayerMovement"
#define FLD_M_SPEED            "m_fMoveSpeed"
#define FLD_M_JUMP             "m_fJumpForce"
#define FLD_LP_MOVE            "m_pMovement"

/* -------- anticheat module cần quét (pattern) -------- */
#define AC_MODULE_HINTS        { "ACE", "anticheat", "TSS", "GSecurity", (const char *)0 }
