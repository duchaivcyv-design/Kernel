# 02 — Xương & Anim (phần quan trọng nhất của v2)

Bản v1 đọc **vị trí tĩnh** của entity (`m_vHeadPos`) → ESP lệch khi target
chạy/nhảy/ngồi. Bản v2 đọc **xương thật theo từng frame**, nên:

- ESP skeleton bám đúng tư thế đang anim (bò, ngồi, nhảy, ngắm)
- aim point = xương + vận tốc × lead → bắn đón đầu chính xác hơn
- biết target đang ở trạng thái nào (`anim.c`)

## 1. Đường đọc xương

### A. Humanoid (chuẩn, ưu tiên)

```objc
Animator.GetBoneTransform(HumanBodyBones bone) -> Transform*
Transform.get_position() -> Vector3
```

`HumanBodyBones` map trong `bone_ios.m`:

| bone_id | HumanBodyBones | số |
|---|---|---|
| HIPS | Hips | 0 |
| SPINE | Spine | 7 |
| CHEST | Chest | 8 |
| UPPER_CHEST | UpperChest | 54 |
| NECK | Neck | 9 |
| HEAD | Head | 10 |
| L/R Arm | Shoulder/UpperArm/LowerArm/Hand | 11-18 |
| L/R Leg | UpperLeg/LowerLeg/Foot | 1-6 |

Chỉ phần xương cần dùng mới gọi `get_position` (mask `BONE_MASK_*`) — mỗi
lần gọi là một il2cpp invoke.

### B. Fallback: BFS Transform con

Khi game không dùng Animator humanoid (hoặc field animator đổi tên), duyệt
`Transform.GetChild(i)` và so tên: `"Bip001 Head"`, `"Head"`, `"mixamorig:Head"`,
`"Bip01 Spine1"`... `bone_ios.m` giữ bảng tên đồng nghĩa.

### C. Cache

`Transform*` của từng xương được cache theo `entity*` — chỉ resolve 1 lần.
Cache xoá khi:
- quá 2s (respawn / đổi skin)
- thiếu > 2 xương trong 10 frame liên tiếp
- `bone_ios_forget(entity)` được gọi

## 2. Tính toán trong `bone.c`

```
bone_begin_frame()   prev[i] = pos[i]; mask = 0
bone_set(i, p)       pos[i] = p; mask |= 1<<i
bone_end_frame()     vel[i] = EMA((pos-prev)/dt, alpha=0.35)
                     anim_amt = clamp(sum(|vel|) / (n * 6.0))
                     hist 4 xương chính push(pos, now)
```

`anim_amt` 0..1:
- 0.0 = đứng yên (target camp)
- 0.2-0.5 = đi bộ
- 0.5-0.9 = chạy / nhảy

## 3. Dự đoán (lead)

```c
lead_s   = bone_lead_time(dist, bullet_speed) * cfg.aim_lead
aim_point = bone_pos + vel * lead_s
```

`bone_lead_time(d, v) = d / v` (bỏ qua gravity — FF dùng hit-scan phần lớn
súng, bullet speed chỉ ảnh hưởng đạn bay xa).

`anim.c` thêm hệ số theo trạng thái:

| Trạng thái | lead_mult | ghi chú |
|---|---|---|
| IDLE | 1.0 | |
| WALK | 1.1 | |
| RUN | 1.35 | |
| JUMP | 1.6 | cần bù thêm trục Y |
| CROUCH | 0.8 | hitbox thấp hơn |
| PRONE | 0.6 | |

`anim_head_bob_comp()` bù dao động đầu khi chạy (bob ±2-4cm) — nếu không bù,
aim sẽ nhấp nhô theo bước chân.

## 4. Fallback xương

`bone_fallback(state, want)` trả xương gần nhất còn đọc được:

```
HEAD -> NECK -> CHEST -> SPINE -> HIPS
```

Lý do: khi target ngồi sau vật cản, `Head` có thể bị occlusion nhưng `Chest`
vẫn đọc được (vị trí vẫn tồn tại trong transform hierarchy). Aim vào chest
vẫn hơn là không aim gì.

## 5. Kiểm tra tên field có đúng không

```bash
python3 tools/gen_layout.py dump.cs --report
```

Ra bảng `macro -> tên field`. Nếu dòng nào `???`:

1. Mở `dump.cs`, tìm class đó, xem field thật
2. Thêm regex vào `tools/gen_layout.py` mục `WANTED`
3. Sinh lại `layout.h`

Trong runtime, kiểm tra bằng tab **Hidden → Status** (hoặc log):
`bone_ios_diag()` trả `animator_ok`, `transform_ok`, `last_bones`.
`last_bones = 0` nghĩa là không đọc được xương nào → sai tên field hoặc
entity không có Animator.

## 6. Hiệu năng

| Việc | Chi phí |
|---|---|
| resolve Transform (lần đầu) | ~20 invoke/entity, 1 lần |
| đọc 6 xương/frame | 6 invoke/entity |
| đọc 20 xương/frame (`esp_skel_all`) | 20 invoke/entity |
| tính toán C | < 5µs/entity |

10 entity, đọc 20 xương, 90Hz: ~18k invoke/s. IL2CPP chịu được (~50-100k/s
trên A12+), nhưng đây là lý do mặc định chỉ đọc `BONE_MASK_CORE` (6 xương)
và bật "All limbs" khi thật cần.
