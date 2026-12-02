# 08 — Giới hạn thật (đọc trước khi tin "anti 100%")

## 1. "Anti 100%" không tồn tại

Chia làm 2 nửa:

### Nửa client — che được gần hết

| Dấu vết | Che được? |
|---|---|
| signature app bị sửa | ✅ hook `getPackageInfo` / `csops` |
| root / jailbreak | ✅ ẩn path (`anti_fs`) |
| frida | ✅ ẩn string + chặn port |
| debugger (ptrace) | ✅ hook `ptrace`/`task_for_pid` |
| csflags | ✅ kernel patch |
| RWX page | ✅ `vm_region` fake + hạ về RX |
| vm_map entry lạ | ✅ kernel `vmfake` |
| dyld image list | ✅ kernel `hide` |
| string "aimbot"/"menu" | ✅ obf + wipe |
| thread tên lạ | ✅ rename |

### Nửa server — KHÔNG che được

Máy chủ Garena giữ dữ liệu thật của trận đấu. Không có lớp client nào sửa
được những thứ sau:

| Tín hiệu | Vì sao lộ |
|---|---|
| **Hit-rate / headshot %** | server đếm số phát bắn vs số trúng. 70% headshot = không phải người |
| **Prefire** | bắn trước khi target vào tầm nhìn; server biết thứ tự sự kiện |
| **Snap 180°** | thời gian quay > tốc độ tay người (~400°/s max) |
| **K/D, win rate** | thống kê dài hạn so với population |
| **Đường đi** | đi thẳng vào người sau tường, không check góc |
| **Survival** | sống sót bất thường ở top rank |
| **Account age** | account mới + stats cao = cờ đỏ |

Anti-cheat server-side thường chạy **theo lô** (batch), không phải realtime:
bạn có thể chơi 2-3 ngày "không sao" rồi bị ban một loạt. Đó là lý do nhiều
người tưởng tool "undetected".

## 2. Cái gì thực sự giúp sống lâu

Không phải kernel. Là **config**:

| Tham số | Khuyến nghị | Lý do |
|---|---|---|
| `aim_smooth` | ≥ 5 | 1-2 = snap tức thời |
| `aim_max_step` | ≤ 45 px/tick | giới hạn tốc độ kéo |
| `aim_fov` | ≤ 120 px | FOV lớn = kéo xa = lộ |
| `aim_reaction_ms` | ≥ 120 | người không phản ứng 0ms |
| `aim_jitter` | 1.5-3 | quỹ đạo không hoàn hảo |
| `aim_lead` | 0.6-0.9 | lead hoàn hảo = bot |
| `speed_mul` | ≤ 1.25 | 2.0 = bay |
| `esp_*` trong ranked | tắt | góc nhìn xuyên tường = report |
| Aim mode | Legit | Silent để lại dấu ở hướng bắn |

Và quan trọng nhất: **account phụ**. Đừng bao giờ dùng account chính.

## 3. Những gì tool này KHÔNG làm

- Không chống ban (chỉ giảm xác suất bị phát hiện *client-side*)
- Không sửa được hành vi bất thường của bạn (bắn xuyên tường vẫn là xuyên tường)
- Không hỗ trợ iOS < 15
- Không chạy trên máy không JB ở mức đầy đủ (mất substrate + kernel)
- Không tự lấy offset kernel (bạn phải điền)
- Không tự biết tên field của bản FF mới (bạn phải dump)
- Không giấu được việc bạn đang dùng nếu server-side đã gắn cờ

## 4. Rủi ro cụ thể

| Rủi ro | Mức |
|---|---|
| Ban tài khoản | cao nếu bật ESP/aim trong ranked |
| Ban thiết bị (device ban) | trung bình — FF có device fingerprint |
| Mất dữ liệu (kernel panic) | thấp — có verify trước khi ghi |
| Bootloop | rất thấp — không sửa system partition |
| Malware từ IPA decrypt nguồn lạ | cao — chỉ dùng nguồn tin cậy |

## 5. Trung thực về code này

- Phần lõi C: viết xong, **79/79 test pass**, compile sạch `-Wall -Wextra`
- Phần ObjC (IL2CPP/UI/overlay): viết theo API thật nhưng **chưa build trên
  macOS/iOS SDK** trong môi trường tạo ra nó → lần build đầu sẽ cần sửa vài chỗ
- Phần kernel: đúng cấu trúc, nhưng **offset phải lấy từ máy bạn**; không có
  offset thì tool tự hạ userland (đã test logic fallback)
- Không có "bản chạy ngay" cho mọi máy — bản chất của loại tool này là vậy

## 6. Nếu bạn muốn giảm rủi ro tối đa

1. Dùng account phụ, không nạp tiền
2. Chỉ bật ESP (không aim) trong casual
3. Tắt hết trong ranked
4. `aim_smooth ≥ 6`, FOV ≤ 90
5. Không bắn xuyên tường khi có người xem
6. Nghỉ 1-2 ngày sau mỗi buổi "test" nếu server có batch analysis
