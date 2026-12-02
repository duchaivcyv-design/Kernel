// ============================================================
// koff.h - bảng offset cấu trúc kernel theo iOS build
//
// ⚠️ ĐÂY LÀ PHẦN DUY NHẤT BẠN BUỘC PHẢI SỬA THEO MÁY.
//    Sai 1 field = panic ngay lần đọc đầu tiên (task/proc walk sai).
//
// Cách lấy offset: docs/04-KERNEL.md (mục "lấy offset")
//   - Từ kernelcache đã giải nén: tìm struct proc / task / vm_map_entry
//   - Hoặc dùng script tools/koff_probe.py trên máy đã JB
//
// Cơ chế an toàn: mỗi bảng có magic + ios_major + ksize.
//   koff_load() chỉ nhận bảng khớp ios_major và vượt qua sanity check
//   (pid offset trỏ đúng vào chính process hiện tại, task->proc trùng lại).
//   Không khớp -> tự hạ xuống chế độ userland (mất stealth, không panic).
// ============================================================
#pragma once

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#define KOFF_MAGIC      0x46464B4Fu   /* 'FFKO' */
#define KOFF_MAX_TABLES 6

typedef struct {
    uint32_t magic;
    uint32_t ios_major;      /* 15, 16, 17 ... */
    uint32_t ios_minor;
    uint32_t size;           /* sizeof(koff_t) lúc build bảng */

    /* ---- struct proc ---- */
    uint32_t proc_pid;       /* pid_t */
    uint32_t proc_ppid;
    uint32_t proc_task;      /* task_t */
    uint32_t proc_ucred;
    uint32_t proc_flag;      /* p_flag */
    uint32_t proc_csflags;   /* p_csflags (uint32) */
    uint32_t proc_textvp;    /* vnode *p_textvp */
    uint32_t proc_name;      /* char p_comm[17] */
    uint32_t proc_list;      /* le_next trong allproc */
    uint32_t proc_ppid_list; /* allproc link dùng chung */

    /* ---- struct task ---- */
    uint32_t task_vm_map;    /* vm_map_t */
    uint32_t task_itk;       /* itk_space */
    uint32_t task_proc;      /* bsd_info (proc *) */
    uint32_t task_threads;   /* thread list head */
    uint32_t task_map;       /* map_t (IOPM) */

    /* ---- struct vm_map ---- */
    uint32_t map_hdr;        /* vm_map_header */
    uint32_t map_hdr_links;  /* vm_map_links (first entry) */
    uint32_t map_pmap;       /* pmap_t */
    uint32_t map_size;

    /* ---- struct vm_map_entry ---- */
    uint32_t vme_links;      /* vm_map_links */
    uint32_t vme_start;      /* vm_offset_t */
    uint32_t vme_end;
    uint32_t vme_object;     /* vmo */
    uint32_t vme_offset;
    uint32_t vme_prot;       /* protection */
    uint32_t vme_maxprot;
    uint32_t vme_flags;
    uint32_t vme_size;       /* sizeof(vm_map_entry) */

    /* ---- pmap / PTE ---- */
    uint32_t pmap_tte;       /* tte_t * */
    uint32_t pmap_ttep;      /* tt entry for kernel */
    uint32_t pmap_ptd;       /* page table descriptor */
    uint32_t pte_shift;      /* 3 thường (8 byte / entry) */

    /* ---- dyld all image infos ---- */
    uint32_t dyld_infos;         /* dyld_all_image_infos * (kernel va) */
    uint32_t dyld_info_array;    /* infoArray */
    uint32_t dyld_info_count;    /* infoArrayCount */
    uint32_t dyld_image_name;    /* imageLoadAddress + path */

    /* ---- thread ---- */
    uint32_t thread_list;    /* thread list le_next */
    uint32_t thread_tid;
    uint32_t thread_proc;    /* thread->task? dùng để map thread->proc */

    /* ---- misc ---- */
    uint32_t kauth_cred_uid;
    uint32_t ucred_ngroups;

    uint32_t reserved[8];
} koff_t;

/* Bảng mặc định (toàn 0 = chưa cấu hình) */
const koff_t *koff_default(void);

/* Nạp bảng thủ công (từ tools/koff_probe.py hoặc dán tay) */
bool koff_load(const koff_t *t);

/* Nạp từ text "key=value" (mỗi dòng 1 offset). Ví dụ:
     ios=16.1
     proc_pid=0x18
     proc_task=0x10
   Tên key trùng tên field trong koff_t (không có tiền tố).
   Trả false nếu thiếu field bắt buộc. */
bool koff_load_kv(const char *text);

/* Nạp từ file (đường dẫn tuyệt đối); dùng trong boot.c */
bool koff_load_file(const char *path);

/* Lấy bảng đang dùng; NULL nếu chưa có bảng hợp lệ */
const koff_t *koff_active(void);

/* true nếu bảng đã qua sanity check với kernel thật */
bool koff_verified(void);

/* Đánh dấu đã verify xong (kproc.c gọi sau khi thử đọc) */
void koff_mark_verified(bool ok, const char *why);

/* In trạng thái ra log (không dùng ở release) */
void koff_dump(void);

#ifdef __cplusplus
}
#endif
