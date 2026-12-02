// ============================================================
// anti_ptrace.c - chặn debugger attach vào process của ta
//
// Các đường anti-cheat hay dùng để phát hiện debug:
//   ptrace(PT_ATTACH/PT_ATTACHEXC, my_pid)     -> tự attach để test
//   task_for_pid(mach_task_self(), my_pid)      -> lấy task port
//   task_get_exception_ports()                  -> thấy debugger đã đăng ký
//   sysctl KERN_PROC_PID > kp_proc.p_flag & P_TRACED
//
// Ở đây:
//   - ptrace: request attach vào pid ta -> giả thành công, KHÔNG attach
//   - task_for_pid: pid ta -> KERN_FAILURE (5)
//   - task_get_exception_ports: trả về 0 port
// ============================================================
#include "anti.h"
#include "hook.h"
#include "../common/log.h"

#include <unistd.h>
#include <errno.h>

#if defined(__APPLE__)
#include <sys/types.h>
#include <mach/mach.h>

/* ---- Khai báo thủ công các hằng số ptrace của Darwin (iOS SDK không có) ---- */
#ifndef PT_TRACE_ME
#define PT_TRACE_ME     0
#endif
#ifndef PT_ATTACH
#define PT_ATTACH       10
#endif
#ifndef PT_ATTACHEXC
#define PT_ATTACHEXC    14
#endif
#ifndef PT_DENY_ATTACH
#define PT_DENY_ATTACH  31
#endif

/* Khai báo extern hàm ptrace vì SDK không có sys/ptrace.h */
extern int ptrace(int request, pid_t pid, caddr_t addr, int data);

typedef int (*ptrace_fn)(int, pid_t, caddr_t, int);
static ptrace_fn orig_ptrace = NULL;

static int my_ptrace(int request, pid_t pid, caddr_t addr, int data) {
    if (pid == getpid()) {
        switch (request) {
            case PT_ATTACH:
            case PT_ATTACHEXC:
            case PT_TRACE_ME:
                /* giả thành công: kẻ tấn công tưởng attach được nhưng
                   không có quyền điều khiển process thật */
                return 0;
            case PT_DENY_ATTACH:
                return 0;
            default:
                break;
        }
    }
    if (!orig_ptrace) { errno = ENOSYS; return -1; }
    return orig_ptrace(request, pid, addr, data);
}

/* ---- task_for_pid ---- */
typedef kern_return_t (*tfp_fn)(mach_port_t, int, mach_port_t *);
static tfp_fn orig_tfp = NULL;

static kern_return_t my_task_for_pid(mach_port_t target, int pid, mach_port_t *out) {
    if (pid == (int)getpid()) {
        if (out) *out = MACH_PORT_NULL;
        return KERN_FAILURE;
    }
    if (!orig_tfp) return KERN_FAILURE;
    return orig_tfp(target, pid, out);
}

/* ---- task_get_exception_ports ---- */
typedef kern_return_t (*tgep_fn)(mach_port_t, exception_mask_t, exception_mask_array_t,
                                 mach_msg_type_number_t *, exception_handler_array_t,
                                 exception_behavior_array_t, thread_state_flavor_array_t);
static tgep_fn orig_tgep = NULL;

static kern_return_t my_task_get_exception_ports(mach_port_t task, exception_mask_t mask,
                                                 exception_mask_array_t masks,
                                                 mach_msg_type_number_t *count,
                                                 exception_handler_array_t handlers,
                                                 exception_behavior_array_t behaviors,
                                                 thread_state_flavor_array_t flavors) {
    if (task == mach_task_self()) {
        /* không có exception port nào -> không có debugger */
        if (count) *count = 0;
        return KERN_SUCCESS;
    }
    if (!orig_tgep) return KERN_FAILURE;
    return orig_tgep(task, mask, masks, count, handlers, behaviors, flavors);
}

bool anti_ptrace_install(void) {
    bool any = false;
    any |= hook_symbol("ptrace", (void *)my_ptrace, (void **)&orig_ptrace);
    any |= hook_symbol("task_for_pid", (void *)my_task_for_pid, (void **)&orig_tfp);
    any |= hook_symbol("task_get_exception_ports",
                       (void *)my_task_get_exception_ports, (void **)&orig_tgep);

    /* tự gọi PT_DENY_ATTACH như lớp phụ (một số anti-cheat tôn trọng nó) */
    if (orig_ptrace) orig_ptrace(PT_DENY_ATTACH, 0, NULL, 0);

    LOGD("anti_ptrace: %s", any ? "ok" : "fail");
    return any;
}

#else

bool anti_ptrace_install(void) { return false; }

#endif
