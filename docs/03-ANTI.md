# 03 — Anti-detection (userland)

3 mức trong menu tab **Hidden → Level**:

| Mức | Bật gì | Chống được | Không chống được |
|---|---|---|---|
| 0 Off | không gì | — | tất cả |
| 1 Basic | sysctl, fs, thread, ptrace | check đơn giản (process list, file JB) | frida, csops, vm_region |
| 2 Strong | + frida, jb, csops, integrity, memory | phần lớn check phổ biến | dyld image list (cần kernel) |
| 3 Deep | + kernel (csflags, hide dylib, vmfake) | gần hết client-side | server-side |

## Bảng: check của anti-cheat ↔ chỗ vá

| Check | Cách anti-cheat làm | Chỗ vá | File |
|---|---|---|---|
| Process list | `sysctl(KERN_PROC_ALL)` | lọc entry pid của ta | `anti_sysctl.c` |
| Đọc thông tin ta | `KERN_PROC_PID`, `proc_pidinfo` | trả `ESRCH` | `anti_sysctl.c` |
| Debugger | `ptrace(PT_ATTACH)`, `task_for_pid` | giả success, `KERN_FAILURE` | `anti_ptrace.c` |
| Exception ports | `task_get_exception_ports` | trả 0 port | `anti_ptrace.c` |
| File JB | `access/stat/fopen` trên `/var/jb`, Cydia... | `ENOENT` | `anti_fs.c` + `anti_jb.c` |
| Env JB | `getenv("DYLD_INSERT_LIBRARIES")` | trả NULL | `anti_jb.c` |
| Frida | `strstr("frida")`, port 27042 | chặn so khớp, chặn connect | `anti_frida.c` |
| csflags | `csops(pid, CS_OPS_STATUS)` | trả flags "sạch" | `anti_csops.c` (userland) / `kern/csflag.c` (kernel) |
| RWX page | `vm_region` tìm `PROT_WRITE|PROT_EXEC` | giả r-x, hạ thật về RX | `anti_memory.c` + `anti_integrity.c` |
| vm_map walk | duyệt `vm_map_entry` | sửa entry (cần kernel) | `kern/vmfake.c` |
| dyld image list | `_dyld_image_count` / kernel walk | xoá entry (cần kernel) | `kern/hide.c` |
| Thread list | đọc tên thread | đổi tên, hook `pthread_getname_np` | `anti_thread.c` |
| String scan | `strings` / memory scan | mã hoá obf, wipe khi đóng menu | `obfstr.c` + `anti_memory.c` |

## Hook engine

Không dùng substrate (để lại trampoline có signature). `anti/hook.c` tự viết:

```
target[0..15]  =  ldr x16, #8 ; br x16 ; .quad replacement
trampoline     =  [16 byte gốc] ; ldr x16, #8 ; br x16 ; .quad target+16
```

- Chỉ ghi 16 byte đầu (hàm ngắn hơn thì bỏ, không hook mù)
- `mprotect` RX→RWX→RX trong cửa sổ rất ngắn
- Có `hook_uninstall` + `hook_uninstall_all` (menu nút **Unload hooks**)
- `anti_tick()` mỗi 4 tick kiểm tra số hook còn sống, mất thì gắn lại

## Che chuỗi

`tools/gen_obfstr.py` sinh bảng mã hoá `c[i] = p[i] ^ ((KEY + i*31) & 0xFF)`,
KEY random mỗi build → hai build khác nhau có bytes khác nhau, signature scan
theo bytes vô hiệu.

Dùng:

```c
const char *s = obf_get(OBF_DYLIB_NAME);   // giải mã vào cache
obf_wipe();                                 // xoá cache (khi đóng menu)
```

Lưu ý: bảng hiện chỉ có 3 chuỗi mẫu. Muốn che thêm thì sửa `STRINGS` trong
`tools/gen_obfstr.py` + enum trong `obf_table.h` (giữ đúng thứ tự).

## Wipe khi đóng menu

`anti_on_menu_close()`:
1. `obf_wipe()` — xoá chuỗi đã giải mã khỏi RAM
2. `anti_memory_wipe_strings()` — ghi 0 vào các chuỗi như `"aimbot"`, `"ffvn"`
3. `anti_memory_protect_menu(true)` — `mprotect(PROT_NONE)` vùng code menu

Lúc đó scanner đọc vào vùng đó sẽ fault. Khi mở menu lại: `PROT_READ|PROT_EXEC`.

> Đừng bật mức 3 khi đang debug: `anti_frida.c` chặn luôn frida của bạn.

## Giới hạn thật của lớp này

- **Không** chống được đọc bộ nhớ trực tiếp từ kernel (nếu anti-cheat chạy
  ở kernel level — FF không làm vậy trên iOS, nhưng có thể thay đổi).
- **Không** chống được phân tích server-side (xem `08-LIMITS.md`).
- Hook inline chỉ an toàn với hàm ≥ 16 byte và không phải hàm `__attribute__((naked))`.
  `anti_sysctl.c` kiểm tra trước khi hook: nếu hàm quá ngắn hoặc đã bị hook
  (16 byte đầu là `ldr x16; br x16`) thì bỏ qua.

## Thứ tự bật (quan trọng)

```
anti_early() → anti_install() → kern_boot_stealth() → ...game load...
```

Nếu bật UI trước anti, cửa sổ lạ xuất hiện trong ~200ms trước khi hook fs/sysctl
kịp cài — cửa sổ đó có thể bị chụp lại bởi check chạy sớm.
