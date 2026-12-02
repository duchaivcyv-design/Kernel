# 01 — Kiến trúc

## Luồng tổng

```
dyld load FFVNMenu.dylib
   │
   ├─ %ctor (Tweak.xm)
   │    ├─ anti_early()        tắt log, đọc cfg.stealth
   │    ├─ anti_install()      hook sysctl/fs/ptrace/frida/csops/vm_region
   │    └─ kern_boot_stealth() libkrw|kfd -> verify offset -> csflags -> hide
   │
   └─ NSTimer 4Hz
        ├─ game_ui_tick()  -> ui_tick + anti_tick
        └─ try_boot()
             └─ game_bind_ready() ? -> features_start() + ui_init()
```

`features.c` chạy một thread 240Hz, chia 3 nhịp:

| Nhịp | Hàm | Việc |
|---|---|---|
| 90Hz | `game_refresh` | đọc entity + xương (mỗi frame vì xương anim) |
| 90Hz | `game_aim_tick` | chọn target, tính delta, kéo touch / silent |
| 20Hz | `game_esp_render` | chiếu xương -> overlay, vẽ |

## Vì sao tách C và ObjC

| Tầng | Ngôn ngữ | Test được trên Linux | Lý do |
|---|---|---|---|
| `src/common`, `src/util`, `src/game/*.c` | C thuần | ✅ | toán nhiều, cần test nhanh |
| `src/game/*.m` | ObjC | ❌ | cần IL2CPP runtime |
| `src/ui`, `src/input` | ObjC | ❌ | cần UIKit/IOKit |
| `src/anti`, `src/kern` | C | ✅ (compile) | dùng POSIX + dlfcn, chỉ chạy trên iOS |

Nhờ vậy 80% khối lượng (xương, anim, aim, quỹ đạo touch) được kiểm tra bằng
`gcc` + 79 assert trước khi tốn thời gian build/deploy lên máy thật.

## Luồng dữ liệu xương

```
Entity (IL2CPP object)
  ├─ Animator.GetBoneTransform(HumanBodyBones)  ─┐
  │                                              ├─> bone_state_t
  └─ Transform.GetChild(...) theo tên (fallback) ─┘        │
                                                           ├─ vel (EMA)
                                                           ├─ hist[4] (ringbuf)
                                                           ├─ anim_amt
                                                           └─ ans
aim_solver: screen = camera_w2s(pos + vel*lead)
esp_draw : skeleton segs -> overlay CGContext
```

## Luồng aim

```
cand[] (mỗi entity một candidate: điểm aim + screen + dist)
   -> aim_choose()   sticky theo id, FOV, ưu tiên xương
   -> aim_step()     smooth (spring/ease) + jitter + max_step
   -> LEGIT  : touch_drag(cross, delta)      [quỹ đạo người]
   -> SILENT : ghi m_LocalPlayer.m_vAimDir    [không đổi tâm nhìn]
```

## Vì sao ESP dùng camera cache

`Camera.WorldToScreenPoint` là il2cpp invoke + boxing Vector3: ~1-3µs/lần.
1 entity = 20 xương, 10 entity = 200 lần/frame = 0.2-0.6ms chỉ để chiếu.
Ở 20Hz vẫn ổn, nhưng khi bật aim + ESP + đọc xương cùng lúc thì tụt fps.

`camera.c` chỉ đọc 3 thứ mỗi frame (position, rotation, fieldOfView) rồi tự
chiếu bằng toán C — nhanh hơn ~100 lần. Nếu đọc fail (field đổi tên) thì
fallback về `WorldToScreenPoint` (chậm nhưng chắc).

---

## Ranh giới module

| Module | Được biết | KHÔNG được biết |
|---|---|---|
| `bone.c` | toán xương | IL2CPP |
| `aim_solver.c` | candidate + cfg | cách bơm touch |
| `aimbot.m` | bone state + solver + touch | UI |
| `esp_draw.c` | bone state + proj callback | overlay |
| `ui/*` | cfg + stats | IL2CPP object |
| `kern/*` | địa chỉ kernel | game logic |

Giữ ranh giới này thì đổi UI không sửa aim, đổi game version chỉ sửa `layout.h`.
