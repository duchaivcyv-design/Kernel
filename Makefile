# ============================================================
#  FFVN Menu v2 — Theos tweak (rootless, iOS 15+, arm64/arm64e)
#
#  Build:   make package FINALPACKAGE=1
#  Test C:  bash scripts/check_local.sh   (không cần macOS)
# ============================================================
export ARCHS = arm64 arm64e
export TARGET = iphone:clang:latest:15.0
export THEOS_PACKAGE_SCHEME = rootless
export DEBUG = 0

INSTALL_TARGET_PROCESSES = FreeFire

include $(THEOS)/makefiles/common.mk

TWEAK_NAME = FFVNMenu

# ---------- entry ----------
FFVNMenu_FILES  = Tweak.xm

# ---------- common (thuần C) ----------
FFVNMenu_FILES += src/common/log.c
FFVNMenu_FILES += src/common/obfstr.c
FFVNMenu_FILES += src/common/obf_table.c
FFVNMenu_FILES += src/common/ringbuf.c
FFVNMenu_FILES += src/common/timing.c

# ---------- util (thuần C) ----------
FFVNMenu_FILES += src/util/vecmath.c
FFVNMenu_FILES += src/util/mat4.c
FFVNMenu_FILES += src/util/quat.c
FFVNMenu_FILES += src/util/smooth.c
FFVNMenu_FILES += src/util/config.c

# ---------- game core (thuần C) ----------
FFVNMenu_FILES += src/game/bone.c
FFVNMenu_FILES += src/game/anim.c
FFVNMenu_FILES += src/game/skeleton.c
FFVNMenu_FILES += src/game/aim_solver.c
FFVNMenu_FILES += src/game/esp_draw.c
FFVNMenu_FILES += src/game/features.c
FFVNMenu_FILES += src/game/entity.c
FFVNMenu_FILES += src/game/weapon.c

# ---------- game ios layer ----------
FFVNMenu_FILES += src/game/camera.c
FFVNMenu_FILES += src/game/il2cpp.m
FFVNMenu_FILES += src/game/bone_ios.m
FFVNMenu_FILES += src/game/anim_ios.m
FFVNMenu_FILES += src/game/esp.m
FFVNMenu_FILES += src/game/aimbot.m
FFVNMenu_FILES += src/game/game_loop.m

# ---------- anti detection ----------
FFVNMenu_FILES += src/anti/hook.c
FFVNMenu_FILES += src/anti/anti_early.c
FFVNMenu_FILES += src/anti/anti_ptrace.c
FFVNMenu_FILES += src/anti/anti_sysctl.c
FFVNMenu_FILES += src/anti/anti_fs.c
FFVNMenu_FILES += src/anti/anti_frida.c
FFVNMenu_FILES += src/anti/anti_jb.c
FFVNMenu_FILES += src/anti/anti_csops.c
FFVNMenu_FILES += src/anti/anti_integrity.c
FFVNMenu_FILES += src/anti/anti_memory.c
FFVNMenu_FILES += src/anti/anti_thread.c

# ---------- kernel layer ----------
FFVNMenu_FILES += src/kern/koff.c
FFVNMenu_FILES += src/kern/koff_kv.c
FFVNMenu_FILES += src/kern/kern.c
FFVNMenu_FILES += src/kern/krw.c
FFVNMenu_FILES += src/kern/backend_libkrw.c
FFVNMenu_FILES += src/kern/backend_kfd.c
FFVNMenu_FILES += src/kern/kproc.c
FFVNMenu_FILES += src/kern/pte.c
FFVNMenu_FILES += src/kern/hide.c
FFVNMenu_FILES += src/kern/csflag.c
FFVNMenu_FILES += src/kern/vmfake.c
FFVNMenu_FILES += src/kern/boot.c

# ---------- input ----------
FFVNMenu_FILES += src/input/touch_path.c
FFVNMenu_FILES += src/input/hid_event.m
FFVNMenu_FILES += src/input/touch.m

# ---------- ui ----------
FFVNMenu_FILES += src/ui/theme.m
FFVNMenu_FILES += src/ui/widgets.m
FFVNMenu_FILES += src/ui/menu.m
FFVNMenu_FILES += src/ui/menu_root.m
FFVNMenu_FILES += src/ui/menu_aim.m
FFVNMenu_FILES += src/ui/menu_esp.m
FFVNMenu_FILES += src/ui/menu_misc.m
FFVNMenu_FILES += src/ui/overlay.m

# ------------------------------------------------------------
# CỜ BIÊN DỊCH — ĐỌC KỸ TRƯỚC KHI SỬA
#
# Theos truyền cờ theo ngôn ngữ của từng file:
#   .c            -> chỉ nhận CFLAGS
#   .m            -> CFLAGS + OBJCFLAGS
#   .mm / .xm     -> CFLAGS + OBJCFLAGS + CCFLAGS + OBJCCFLAGS   (ObjC++)
#
# => TUYỆT ĐỐI KHÔNG đặt "-std=gnu11" vào CFLAGS / CCFLAGS / OBJCFLAGS,
#    vì .xm và .mm được biên dịch bằng Objective-C++ và clang sẽ chết ngay:
#      error: invalid argument '-std=gnu11' not allowed with 'Objective-C++'
#    C (.c) không cần khai báo std vì clang mặc định đã là gnu17 (> C11),
#    code C11/C99 vẫn build bình thường.
#    Chuẩn C++ chỉ khai báo ở OBJCCFLAGS (chỉ áp cho .mm/.xm).
# ------------------------------------------------------------
FFVNMenu_CFLAGS   = -I$(THEOS_PROJECT_DIR)/src -O2 -fvisibility=hidden \
                    -fno-stack-protector -Wall -Wno-unused-function -Wno-unused-variable \
                    -Wno-deprecated-declarations -Wno-unused-command-line-argument
FFVNMenu_OBJCFLAGS  = -fobjc-arc
FFVNMenu_OBJCCFLAGS = -fobjc-arc -std=gnu++17
FFVNMenu_FRAMEWORKS = UIKit Foundation QuartzCore CoreGraphics CoreFoundation CoreMotion
FFVNMenu_PRIVATE_FRAMEWORKS = IOKit
# Không link substrate: hook engine trong src/anti/hook.c tự viết (xem hook.h),
# trong code không có lời gọi MSHookFunction/MSHookMessageEx nào.
# Symbol hệ thống đã được giải bằng -Wl,-undefined,dynamic_lookup bên dưới,
# nên bỏ -lsubstrate để tránh "ld: library not found for -lsubstrate"
# khi Theos không kèm sẵn lib đó.
# -Wl,-x : strip toàn bộ local symbol ngay ở bước link (thay cho việc strip
#          thủ công sau khi link — xem ghi chú bên dưới).
FFVNMenu_LDFLAGS  = -Wl,-undefined,dynamic_lookup -Wl,-dead_strip -Wl,-no_deduplicate -Wl,-x

include $(THEOS_MAKE_PATH)/tweak.mk

# ------------------------------------------------------------
# KHÔNG tự thêm rule strip sau khi link
#
# Theos đã tự strip dylib rồi (log: "==> Stripping FFVNMenu (arm64e)…").
# Rule tự viết kiểu này sẽ chết:
#
#   after-FFVNMenu-all::
#       @if [ -f "…dylib" ]; then \
#           $(ECHO_STRIPPING) FFVNMenu.dylib; \      # <-- SAI
#           $(TARGET_STRIP) --strip-all "…dylib"; \
#       fi
#
# vì $(ECHO_STRIPPING) của Theos expand thành:
#   @(printf "\e[0;3%im==> …%s…\e[m\n" 4 "Stripping …"); set -o pipefail; (
# tức là nó MỞ một subshell và chờ lệnh strip thật đứng ngay sau, còn dấu "@"
# chỉ có tác dụng khi nằm ở ĐẦU dòng recipe. Đem nó đi theo sau "then" hoặc
# đem "FFVNMenu.dylib" làm đối số cho nó → bash:
#   syntax error near unexpected token `printf'
#
# Ngoài ra rule after-…-all chạy sau bước Merging/Signing của Theos, strip ở
# đó sẽ làm hỏng chữ ký của dylib rootless. Muốn giảm symbol thì dùng -Wl,-x
# ở LDFLAGS như trên, hoặc $(TWEAK_NAME)_STRIP_FLAGS nếu cần strip mạnh hơn.
# ------------------------------------------------------------

after-install::
	install.exec "killall -9 FreeFire || true"
