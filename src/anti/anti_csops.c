// ============================================================
// anti_csops.c - giả kết quả csops() cho process của ta
//
// Anti-cheat gọi:
//   csops(pid, CS_OPS_STATUS, &flags, sizeof(flags))
//   csops_audittoken(...)
// để đọc p_csflags của process. Nếu thấy CS_DEBUGGED / thiếu CS_VALID /
// có CS_HARD -> kết luận "bị inject".
//
// Ở đây: với pid == getpid() và op == CS_OPS_STATUS, trả flags "sạch".
// Các op khác (CS_OPS_ENTITLEMENTS_BLOB...) trả như bản gốc, trừ khi
// caller yêu cầu ẩn -> trả ENOENT.
// ============================================================
#include "anti.h"
#include "hook.h"
#include "../common/log.h"

#include <string.h>
#include <errno.h>
#include <unistd.h>

#if defined(__APPLE__)
#include <sys/types.h>

/* giá trị op (bsd/sys/codesign.h) */
#define CS_OPS_STATUS            0
#define CS_OPS_MARKINVALID       2
#define CS_OPS_MARKHARD          4
#define CS_OPS_MARKKILL          5
#define CS_OPS_ENTITLEMENTS_BLOB 7
#define CS_OPS_IDENTITY          11

#define CS_VALID_F          0x00000001u
#define CS_PLATFORM_F       0x04000000u
#define CS_DYLD_PLATFORM_F  0x00020000u

typedef int (*csops_fn)(pid_t, unsigned int, void *, size_t);
static csops_fn orig_csops = NULL;

static uint32_t fake_flags(void) {
    return CS_VALID_F | CS_PLATFORM_F | CS_DYLD_PLATFORM_F;
}

static int my_csops(pid_t pid, unsigned int op, void *buf, size_t size) {
    if (pid == getpid()) {
        switch (op) {
            case CS_OPS_STATUS:
                if (buf && size >= sizeof(uint32_t)) {
                    uint32_t f = fake_flags();
                    memcpy(buf, &f, sizeof(f));
                    return 0;
                }
                errno = EINVAL;
                return -1;

            case CS_OPS_ENTITLEMENTS_BLOB:
                /* trả blob rỗng thay vì entitlements của tweak */
                if (buf && size >= 8) {
                    memset(buf, 0, size > 64 ? 64 : size);
                    return 0;
                }
                errno = ENOENT;
                return -1;

            case CS_OPS_IDENTITY:
                if (buf && size >= 8) {
                    memset(buf, 0, size > 8 ? 8 : size);
                    return 0;
                }
                errno = ENOENT;
                return -1;

            case CS_OPS_MARKINVALID:
            case CS_OPS_MARKHARD:
            case CS_OPS_MARKKILL:
                /* chặn tự đánh dấu invalid/kill */
                return 0;

            default:
                break;
        }
    }
    return orig_csops ? orig_csops(pid, op, buf, size) : -1;
}

bool anti_csops_install(void) {
    bool any = false;
    any |= hook_symbol("csops", (void *)my_csops, (void **)&orig_csops);
    /* csops_audittoken có chữ ký khác; hook cùng kiểu, chỉ dùng cho status */
    any |= hook_symbol("csops_audittoken", (void *)my_csops, NULL);
    LOGD("anti_csops: %s", any ? "ok" : "fail");
    return any;
}

#else

bool anti_csops_install(void) { return false; }

#endif
