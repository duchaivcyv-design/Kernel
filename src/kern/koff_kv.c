// ============================================================
// koff_kv.c - nạp bảng offset từ text key=value
//
// Vì sao cần: offset kernel khác nhau theo từng iOS build (15.0 -> 17.x).
// Hardcode 6 bảng là vô nghĩa nếu không có thiết bị tương ứng để verify.
// Thay vào đó: cho phép nạp từ file text -> người dùng lấy offset đúng máy
// (tools/koff_probe.py hoặc dán tay từ kernelcache) rồi bỏ file vào máy.
//
// File mẫu: tools/koff.sample
// Đường dẫn mặc định: /var/mobile/Library/Preferences/ffvn.koff
// ============================================================
#include "koff.h"
#include "../common/log.h"

#include <stdio.h>
#include <string.h>
#include <stdlib.h>

typedef struct { const char *name; uint32_t *p; } kv_field_t;

#define F(n) { #n, &t.n }

static int parse_u32(const char *s, uint32_t *out) {
    if (!s || !out) return 0;
    while (*s == ' ' || *s == '\t') s++;
    char *end = NULL;
    unsigned long v = strtoul(s, &end, 0);   /* 0x.. hoặc số thập phân */
    if (end == s) return 0;
    *out = (uint32_t)v;
    return 1;
}

bool koff_load_kv(const char *text) {
    if (!text) return false;

    koff_t t;
    memset(&t, 0, sizeof(t));
    t.magic = KOFF_MAGIC;
    t.size  = sizeof(koff_t);

    kv_field_t fields[] = {
        F(proc_pid), F(proc_ppid), F(proc_task), F(proc_ucred), F(proc_flag),
        F(proc_csflags), F(proc_textvp), F(proc_name), F(proc_list), F(proc_ppid_list),
        F(task_vm_map), F(task_itk), F(task_proc), F(task_threads), F(task_map),
        F(map_hdr), F(map_hdr_links), F(map_pmap), F(map_size),
        F(vme_links), F(vme_start), F(vme_end), F(vme_object), F(vme_offset),
        F(vme_prot), F(vme_maxprot), F(vme_flags), F(vme_size),
        F(pmap_tte), F(pmap_ttep), F(pmap_ptd), F(pte_shift),
        F(dyld_infos), F(dyld_info_array), F(dyld_info_count), F(dyld_image_name),
        F(thread_list), F(thread_tid), F(thread_proc),
        F(kauth_cred_uid), F(ucred_ngroups),
    };
    const int nf = (int)(sizeof(fields) / sizeof(fields[0]));

    /* copy để tokenize */
    char *buf = strdup(text);
    if (!buf) return false;

    int seen = 0;
    char *save = NULL;
    for (char *line = strtok_r(buf, "\n\r", &save); line;
         line = strtok_r(NULL, "\n\r", &save)) {

        while (*line == ' ' || *line == '\t') line++;
        if (*line == '#' || *line == 0) continue;

        char *eq = strchr(line, '=');
        if (!eq) continue;

        *eq = 0;
        char *key = line;
        char *val = eq + 1;

        /* trim key */
        char *ke = key + strlen(key);
        while (ke > key && (ke[-1] == ' ' || ke[-1] == '\t')) *--ke = 0;

        if (strcmp(key, "ios") == 0) {
            unsigned maj = 0, min = 0;
            if (sscanf(val, "%u.%u", &maj, &min) >= 1) {
                t.ios_major = maj;
                t.ios_minor = min;
            }
            continue;
        }

        for (int i = 0; i < nf; i++) {
            if (strcmp(key, fields[i].name) == 0) {
                if (parse_u32(val, fields[i].p)) seen++;
                break;
            }
        }
    }
    free(buf);

    if (seen < 6) {
        LOGE("koff_kv: chi doc duoc %d field (can >= 6)", seen);
        return false;
    }
    LOGI("koff_kv: doc %d field, ios %u.%u", seen, t.ios_major, t.ios_minor);
    return koff_load(&t);
}

bool koff_load_file(const char *path) {
    if (!path) return false;
    FILE *f = fopen(path, "rb");
    if (!f) { LOGD("koff_kv: khong mo duoc %s", path); return false; }

    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (n <= 0 || n > 64 * 1024) { fclose(f); return false; }

    char *buf = malloc((size_t)n + 1);
    if (!buf) { fclose(f); return false; }
    size_t got = fread(buf, 1, (size_t)n, f);
    buf[got] = 0;
    fclose(f);

    bool ok = koff_load_kv(buf);
    free(buf);
    return ok;
}
