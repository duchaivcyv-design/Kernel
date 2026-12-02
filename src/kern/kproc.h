// ============================================================
// kproc.h - tìm & sửa struct proc/task trong kernel
//
// Cách tìm proc của chính mình (không cần symbol allproc):
//   1. Quét vùng __DATA của kernelcache (base .. base+0x3000000)
//   2. Ứng viên: *(u32*)(p+proc_pid) == getpid()
//      && *(u64*)(p+proc_task) là con trỏ kernel
//      && p_comm (p+proc_name) khớp tên process ("FreeFire")
//   3. Verify: task->proc == p  (nếu offset đúng thì vòng này khép kín)
// Sai offset => không tìm thấy => trả false, KHÔNG panic.
// ============================================================
#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <sys/types.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint64_t proc;
    uint64_t task;
    uint64_t vm_map;
    uint64_t ucred;
    int      pid;
    uint32_t csflags;
} kproc_ref_t;

/* tìm proc theo pid (quét kernel data). Trả 0 nếu không thấy. */
uint64_t kproc_find_pid(int pid);

/* proc của chính process này (cache lại; gọi kproc_forget() khi cần dò lại) */
bool kproc_self(kproc_ref_t *out);
void kproc_forget(void);

/* đọc từng field, có kiểm tra con trỏ */
uint64_t kproc_task(uint64_t proc);
uint64_t kproc_vm_map(uint64_t proc);
uint64_t kproc_ucred(uint64_t proc);
int      kproc_pid(uint64_t proc);
bool     kproc_comm(uint64_t proc, char *out, int cap);

/* --- csflags (code signing) --- */
uint32_t kproc_csflags(uint64_t proc);
bool     kproc_set_csflags(uint64_t proc, uint32_t flags);
bool     kproc_or_csflags(uint64_t proc, uint32_t bits);
bool     kproc_clear_csflags(uint64_t proc, uint32_t bits);

/* --- ẩn khỏi danh sách process (unlink allproc, giữ nguyên để không crash) --- */
bool kproc_unlink(uint64_t proc);
bool kproc_relink(uint64_t proc);

/* --- verify bảng offset: task->proc == proc && pid khớp --- */
bool kproc_verify_offsets(void);

/* số proc quét được trong lần dò gần nhất (chẩn đoán) */
int kproc_scan_hits(void);

#ifdef __cplusplus
}
#endif
