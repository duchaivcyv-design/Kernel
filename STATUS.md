# STATUS — FFVN Menu v2

## v2.1 (2026-12-02) — fix lỗi build trên GitHub Actions

### Lỗi gặp phải
```
==> Compiling Tweak.xm (arm64)…
error: invalid argument '-std=gnu11' not allowed with 'Objective-C++'
make[3]: *** [.theos/obj/arm64/Tweak.xm.o] Error 1
make: *** [FFVNMenu.all.tweak.variables] Error 2
```

### Nguyên nhân
`Makefile` đặt `-std=gnu11` vào **CCFLAGS** và **OBJCFLAGS**.

Theos ghép cờ theo ngôn ngữ của từng file
(`theos/makefiles/instance/rules.mk`):

| File | Cờ được truyền |
|------|----------------|
| `.c` | CFLAGS |
| `.m` | CFLAGS + OBJCFLAGS |
| `.mm` / `.xm` | CFLAGS + OBJCFLAGS + **CCFLAGS** + OBJCCFLAGS |

`Tweak.xm` được Logos sinh ra `.mm` rồi biên dịch bằng `-x objective-c++`,
mà nó vẫn nhận CCFLAGS/OBJCFLAGS → `-std=gnu11` rơi vào ObjC++ → clang dừng ngay.
Lỗi không nằm ở code, chỉ ở cờ trong Makefile.

### Đã sửa
1. `Makefile` — bỏ `-std=gnu11` khỏi CCFLAGS/OBJCFLAGS:
   - `CFLAGS`: chỉ còn tối ưu + include + warning (không có `-std`)
   - `OBJCFLAGS  = -fobjc-arc`
   - `OBJCCFLAGS = -fobjc-arc -std=gnu++17` ← chuẩn C++ chỉ khai ở đây
   - C (.c) không khai `-std` vì clang mặc định đã là gnu17 (bao trùm C11)
2. `Makefile` — bỏ `FFVNMenu_LIBRARIES = substrate`:
   hook engine là code tự viết (`src/anti/hook.c`), trong project không có
   lời gọi `MSHookFunction`/`MSHookMessageEx` nào, nên không cần `-lsubstrate`
   (tránh `ld: library not found for -lsubstrate`).
   Symbol hệ thống vẫn giải bằng `-Wl,-undefined,dynamic_lookup`.
3. `Tweak.xm` — khai báo `game_ui_tick()` bọc `extern "C"`.
   File `.xm` là ObjC++ nên khai báo trần sẽ bị **mangle tên C++**
   (`__Z12game_ui_tickv`); với `dynamic_lookup` linker không báo lỗi
   nhưng lúc chạy gọi hàm sẽ crash. Đây là lỗi tiềm ẩn đi kèm, đã chặn trước.

### Đã kiểm tra lại
- `python3 tools/check_project.py` → PASS (60 file khai báo, 243 include, 0 symbol thiếu)
- `bash scripts/check_local.sh --tests-only` → 79 passed, 0 failed
- Mô phỏng ghép cờ như Theos: cờ tới ObjC++ chỉ còn `-std=gnu++17`

### Chưa kiểm được (không có macOS/iOS SDK ở đây)
Compile thật bằng clang + SDK iOS chỉ chạy được trên runner macOS.
Nếu CI còn báo lỗi ở file .m khác thì gửi log, sửa tiếp đúng file đó.

## Hai chỗ vẫn phải điền trước khi chạy thật
1. `src/game/layout.h` — sinh từ `dump.cs` đúng version FF VN đang chơi.
2. `src/kern/koff.h` — offset kernel đúng iOS build trên máy (xem `docs/KOFF.md`),
   thiếu thì tool tự hạ xuống chế độ userland, không panic.
