# 04 — Lớp kernel (deep hide)

Chỉ dùng khi: máy **đã jailbreak**, có `libkrw` hoặc `libkfd`, và bạn đã điền
offset đúng máy.

## 1. Backend

| Backend | Prio | Lấy từ | Ghi chú |
|---|---|---|---|
| `libkrw` | 100 | dylib của JB (Dopamine/palera1n...) | chuẩn, ổn định nhất |
| `kfd` | 90 | `libkfd.dylib` (kfd project) | iOS 15-17, tự open session |
| `user` | 0 | — | mọi kern_read/write đều fail, không crash |

`kern_init()` probe theo prio, dùng cái đầu tiên OK. Backend chết (fail > 8 lần
liên tiếp) → tự hạ về `user`, không panic.

## 2. Chuỗi 6 bước (`kern/boot.c`)

```
1. koff_load_file(/var/mobile/Library/Preferences/ffvn.koff)
2. kern_init()                    -> libkrw | kfd
3. kproc_verify_offsets()         -> task->proc == proc, pid khớp, vme start<end
4. csflag_grant_self()            -> CS_VALID | CS_PLATFORM_BINARY | CS_DYLD_PLATFORM
5. hide_all_images()              -> xoá entry ta khỏi dyld_all_image_infos
6. hide_vm_region(module)         -> sửa vm_map_entry
```

Hàm trả số bước thành công (0..6). Menu hiển thị ở tab Hidden.

## 3. Lấy offset — `ffvn.koff`

Offset kernel **khác nhau mỗi iOS build**. Không có bảng chung. Cách lấy:

### Cách A: từ kernelcache đã giải nén

```bash
# trên máy (đã JB, có công cụ)
# 1. lấy kernelcache
#    /System/Library/Caches/com.apple.kernelcaches/kernelcache
# 2. giải nén (img4)
img4 -i kernelcache -o kcache.raw
# 3. load vào IDA / Ghidra, base 0xfffffff007004000
```

Tìm các symbol / struct:

| Field | Cách tìm |
|---|---|
| `proc_pid` | struct proc: `p_pid` gần đầu (0x10-0x68 tuỳ bản) |
| `proc_task` | `p_task` (con trỏ, 8 byte) |
| `proc_list` | `p_list` (LIST_ENTRY: next/prev) |
| `task_vm_map` | struct task: `map` (vm_map_t) |
| `task_proc` | `bsd_info` (proc *) |
| `map_hdr` | struct vm_map: `hdr` |
| `vme_start/end` | struct vm_map_entry: links(4×8) rồi start/end |
| `vme_size` | `sizeof(vm_map_entry)` — thường 0x80/0x88/0x90 |
| `pmap_tte` | struct pmap: `tte` |
| `dyld_infos` | symbol `dyld_all_image_infos` (offset từ kernel base) |

### Cách B: dùng `jailbreak` có sẵn + đọc thử

Điền dần từng field, chạy `kern_boot_stealth()` sau mỗi lần, xem log:

```
kproc: tim thay proc pid=1234 tai 0xfffffff... (1 hit)
boot: buoc 3 fail (offset khong khop)
```

Nếu `buoc 2` OK mà `buoc 3` fail → `proc_pid`/`proc_task`/`task_proc` sai.
Đúng thì log ra `verify OK`.

### Định dạng file

```
# ffvn.koff — offset cho iPhone X, iOS 16.1
ios=16.1
proc_pid=0x18
proc_task=0x10
proc_list=0x8
proc_csflags=0x1b8
task_vm_map=0x20
task_proc=0x2c0
task_threads=0x28
map_hdr=0x10
map_hdr_links=0x0
map_pmap=0x48
vme_links=0x0
vme_start=0x10
vme_end=0x18
vme_object=0x40
vme_prot=0x50
vme_maxprot=0x54
vme_flags=0x58
vme_size=0x88
pmap_tte=0x30
pte_shift=3
dyld_infos=0x...        # offset symbol từ kernel base
```

Mẫu đầy đủ: `tools/koff.sample`. Copy sang máy:

```bash
scp ffvn.koff root@device:/var/mobile/Library/Preferences/
```

> Giá trị trong `tools/koff.sample` là **ví dụ minh hoạ**, không phải offset
> thật của bất kỳ build nào. Dùng nguyên sẽ fail verify (an toàn) — nhưng đừng
> tưởng nó chạy được.

## 4. Từng kỹ thuật

### 4.1. csflags (`kern/csflag.c`)

Anti-cheat đọc `p_csflags` để biết process có bị inject:

```
CS_VALID(0x1) | CS_PLATFORM_BINARY(0x4000000) | CS_DYLD_PLATFORM(0x20000)
```

Đồng thời bỏ `CS_DEBUGGED`, `CS_ENFORCEMENT`, `CS_REQUIRE_LV`.

### 4.2. Ẩn dylib (`kern/hide.c`)

`dyld_all_image_infos`:

```
0x00 version
0x04 infoArrayCount
0x08 infoArray  ->  mỗi entry 0x18 byte
                    +0x00 imageLoadAddress
                    +0x08 imageFilePath
```

Chiến lược: swap entry của ta với entry cuối, giảm count. Không `memmove`
cả mảng (dyld có thể đang đọc giữa lúc sửa → crash).

### 4.3. Giả vm_region (`kern/vmfake.c`)

Đi bộ `vm_map_entry` của chính process:

```
vm_map + map_hdr (vm_map_header)
  + links.next -> entry đầu
entry + 0x00 prev, +0x08 next, +0x10 start, +0x18 end
```

Với entry chứa module của ta:
- `maxprot` = READ|EXEC (giống `__TEXT` shared cache)
- `protection` bỏ WRITE
- `flags` bỏ `VM_PROT_COPY`, `VM_IO`
- `hide_entry`: kéo `start` lên sát `end` (giữ 1 page để kernel không panic
  khi process munmap)

### 4.4. Ghi code r-x (`kern/pte.c`)

Muốn patch `.text` của chính mình mà không để lại dấu `mprotect(RW)`:

```
tte_idx = (va >> 34) & 7
ptd_idx = (va >> 23) & 0x7FF
pte_idx = (va >> 12) & 0x7FF

p = pmap + pmap_tte + tte_idx*8
p = page_of(*p) + ptd_idx*8
p = page_of(*p) + pte_idx*8
```

Sửa AP bits (`AP[2]=0` → cho ghi), `memcpy`, khôi phục, `tlbi vae1is`.
`vm_map` protection **không đổi** → `vm_region` vẫn thấy r-x.

> iOS 15+ PPL: trang của app/dylib **không** nằm trong PPL range (chỉ kernel
> `__TEXT` + shared cache). Nên cách này dùng được cho tweak của ta.

## 5. An toàn

- Verify trước khi dùng: `task->proc == proc`, `pid` khớp, `vme.start < vme.end`.
  Sai → dừng, không ghi gì.
- Mọi hàm kernel đều trả `bool`, không assert, không `panic()`.
- Fail > 8 lần liên tiếp → hạ backend về `user`.
- Không patch code của game (chỉ code của ta + struct của ta).

## 6. Khi nào KHÔNG nên bật

- Đang debug (kernel + frida hook đá nhau)
- iOS vừa update (offset cũ → verify fail, tool tự hạ userland)
- Máy không JB: `kern_init` trả `KB_USER`, mọi bước 2-6 bỏ qua
