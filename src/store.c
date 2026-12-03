// The watch's own storage (store.h): LittleFS in the partition "storage", mounted at /st.
// Every operation runs in one task of its own with an internal stack: reading or writing the flash
// turns the caches off, and a task whose stack is in PSRAM (the custom face loader, the Bluetooth
// worker's callers...) must not be the one doing it. Callers hand it a job and wait. Its stack is in
// the RTC fast memory (8 KB, internal, allowed with the caches off, and no use to the microSD's DMA),
// not in the scarce DRAM; pinned to core 0, the core that memory is meant for. LittleFS's buffers are
// in PSRAM (CONFIG_LITTLEFS_MALLOC_STRATEGY_SPIRAM): the flash driver copies through small pieces.
// Reads go through a small internal buffer: a PSRAM destination makes the flash driver ask for an
// internal bounce buffer as big as the read (up to 16 KB), and internal RAM is what runs short.
#include "store.h"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "esp_heap_caps.h"
#include "esp_littlefs.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#define ROOT "/st"
#define LABEL "storage"
#define PATH_MAX_ 160

static const char *TAG = "store";
static bool s_ok;

enum { OP_MOUNT, OP_SPACE, OP_READ, OP_WRITE, OP_LIST, OP_SIZE, OP_RMDIR, OP_SBEGIN, OP_SWRITE, OP_SEND };
typedef struct {
    int op;
    const char *path;
    const void *data;
    size_t len, max;
    void *out;
    size_t *out_len;
    char (*names)[16];
    int n;
    uint32_t *a, *b;
    intptr_t ret;
} job_t;

static SemaphoreHandle_t s_call;  // one caller at a time
static SemaphoreHandle_t s_go, s_done;
static job_t *volatile s_job;
static TaskHandle_t s_task;

// ---------------------------------------------------------------- in the store task

static bool full_path(char *dst, const char *path)
{
    if (!path || path[0] != '/' || strstr(path, "..")) return false;
    return snprintf(dst, PATH_MAX_, ROOT "%s", path) < PATH_MAX_;
}

// Every folder above the file, the ones not there yet
static void make_dirs(char *full)
{
    for (char *p = full + strlen(ROOT) + 1; (p = strchr(p, '/')); p++) {
        *p = 0;
        mkdir(full, 0775);
        *p = '/';
    }
}

static bool do_mount(void)
{
    esp_vfs_littlefs_conf_t conf = {.base_path = ROOT, .partition_label = LABEL, .format_if_mount_failed = true};
    esp_err_t err = esp_vfs_littlefs_register(&conf);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "mount: %s", esp_err_to_name(err));
        return false;
    }
    size_t total = 0, used = 0;
    esp_littlefs_info(LABEL, &total, &used);
    ESP_LOGI(TAG, "mounted: %u KB used of %u KB", (unsigned)(used / 1024), (unsigned)(total / 1024));
    return true;
}

static bool do_space(uint32_t *total, uint32_t *free_b)
{
    size_t t = 0, u = 0;
    if (esp_littlefs_info(LABEL, &t, &u) != ESP_OK) return false;
    if (total) *total = t;
    if (free_b) *free_b = t > u + STORE_RESERVE ? t - u - STORE_RESERVE : 0;
    return true;
}

static void *do_read(const char *path, size_t max, size_t *len)
{
    static char full[PATH_MAX_];
    if (!full_path(full, path)) return NULL;
    int fd = open(full, O_RDONLY);
    if (fd < 0) return NULL;
    struct stat st;
    uint8_t *buf = NULL;
    if (fstat(fd, &st) == 0 && st.st_size >= 0 && (size_t)st.st_size <= max &&
        (buf = heap_caps_malloc(st.st_size + 1, MALLOC_CAP_SPIRAM))) {
        size_t n = st.st_size, off = 0, bounce_n = 4096;
        uint8_t *bounce = heap_caps_malloc(bounce_n, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
        if (!bounce) bounce = heap_caps_malloc(bounce_n = 512, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
        while (off < n) {
            size_t want = n - off;
            ssize_t got;
            if (bounce) {
                if (want > bounce_n) want = bounce_n;
                got = read(fd, bounce, want);
                if (got > 0) memcpy(buf + off, bounce, got);
            } else {
                got = read(fd, buf + off, want);  // no internal RAM at all: the driver bounces it itself
            }
            if (got <= 0) break;
            off += got;
        }
        free(bounce);
        if (off != n) {
            free(buf);
            buf = NULL;
        } else {
            buf[n] = 0;
            *len = n;
        }
    }
    close(fd);
    return buf;
}

static bool write_all(int fd, const uint8_t *p, size_t len)
{
    while (len) {
        ssize_t w = write(fd, p, len);
        if (w <= 0) return false;
        p += w;
        len -= w;
    }
    return true;
}

// <path>.part, then renamed over the old one (LittleFS replaces it in one step)
static bool do_write(const char *path, const void *data, size_t len)
{
    static char full[PATH_MAX_], part[PATH_MAX_ + 8];
    if (!full_path(full, path)) return false;
    make_dirs(full);
    snprintf(part, sizeof(part), "%s.part", full);
    int fd = open(part, O_WRONLY | O_CREAT | O_TRUNC, 0664);
    if (fd < 0) {
        ESP_LOGW(TAG, "open %s: errno %d", part, errno);
        return false;
    }
    bool ok = write_all(fd, data, len);
    ok = close(fd) == 0 && ok;
    if (ok) ok = rename(part, full) == 0;
    if (!ok) {
        ESP_LOGW(TAG, "write %s (%u bytes) failed: errno %d", full, (unsigned)len, errno);
        unlink(part);
    }
    return ok;
}

static int do_list(const char *path, char (*names)[16], int max)
{
    static char full[PATH_MAX_];
    if (!full_path(full, path)) return 0;
    DIR *d = opendir(full);
    if (!d) return 0;
    int n = 0;
    struct dirent *e;
    while (n < max && (e = readdir(d)))
        if (e->d_name[0] != '.') strlcpy(names[n++], e->d_name, 16);
    closedir(d);
    return n;
}

static uint32_t do_size(const char *path)
{
    static char full[PATH_MAX_], f[PATH_MAX_ + 64];
    if (!full_path(full, path)) return 0;
    struct stat st;
    if (stat(full, &st) != 0) return 0;
    if (!S_ISDIR(st.st_mode)) return st.st_size;
    uint32_t sum = 0;
    DIR *d = opendir(full);
    struct dirent *e;
    while (d && (e = readdir(d)))
        if (e->d_name[0] != '.' && snprintf(f, sizeof(f), "%s/%s", full, e->d_name) < (int)sizeof(f) && stat(f, &st) == 0 &&
            !S_ISDIR(st.st_mode))
            sum += st.st_size;
    if (d) closedir(d);
    return sum;
}

static bool do_rmdir(const char *path)
{
    static char full[PATH_MAX_], f[PATH_MAX_ + 64];
    if (!full_path(full, path) || strlen(path) < 3) return false;
    DIR *d = opendir(full);
    struct dirent *e;
    while (d && (e = readdir(d)))  // one level: a custom face's own files
        if (e->d_name[0] != '.' && snprintf(f, sizeof(f), "%s/%s", full, e->d_name) < (int)sizeof(f)) unlink(f);
    if (d) closedir(d);
    return rmdir(full) == 0;
}

static int s_sfd = -1;
static char s_spath[PATH_MAX_], s_spart[PATH_MAX_ + 8];

static bool do_sbegin(const char *path)
{
    if (s_sfd >= 0) return false;
    if (!full_path(s_spath, path)) return false;
    make_dirs(s_spath);
    snprintf(s_spart, sizeof(s_spart), "%s.part", s_spath);
    s_sfd = open(s_spart, O_WRONLY | O_CREAT | O_TRUNC, 0664);
    if (s_sfd < 0) ESP_LOGW(TAG, "open %s: errno %d", s_spart, errno);
    return s_sfd >= 0;
}

static bool do_send(bool keep)
{
    if (s_sfd < 0) return false;
    bool ok = close(s_sfd) == 0 && keep;
    s_sfd = -1;
    if (ok) ok = rename(s_spart, s_spath) == 0;
    if (!ok) unlink(s_spart);
    return ok;
}

static void store_task(void *arg)
{
    for (;;) {
        xSemaphoreTake(s_go, portMAX_DELAY);
        job_t *j = s_job;
        switch (j->op) {
        case OP_MOUNT: j->ret = do_mount(); break;
        case OP_SPACE: j->ret = do_space(j->a, j->b); break;
        case OP_READ: j->ret = (intptr_t)do_read(j->path, j->max, j->out_len); break;
        case OP_WRITE: j->ret = do_write(j->path, j->data, j->len); break;
        case OP_LIST: j->ret = do_list(j->path, j->names, j->n); break;
        case OP_SIZE: j->ret = do_size(j->path); break;
        case OP_RMDIR: j->ret = do_rmdir(j->path); break;
        case OP_SBEGIN: j->ret = do_sbegin(j->path); break;
        case OP_SWRITE: j->ret = s_sfd >= 0 && write_all(s_sfd, j->data, j->len); break;
        case OP_SEND: j->ret = do_send(j->n); break;
        }
        xSemaphoreGive(s_done);
    }
}

// ---------------------------------------------------------------- callers

static intptr_t run(job_t *j)
{
    if (!s_task || (!s_ok && j->op != OP_MOUNT)) return 0;
    xSemaphoreTake(s_call, portMAX_DELAY);
    s_job = j;
    xSemaphoreGive(s_go);
    xSemaphoreTake(s_done, portMAX_DELAY);
    xSemaphoreGive(s_call);
    return j->ret;
}

bool store_init(void)
{
    if (s_task) return s_ok;
    s_call = xSemaphoreCreateMutex();
    s_go = xSemaphoreCreateBinary();
    s_done = xSemaphoreCreateBinary();
    // its stack internal (it is the one that touches the flash): RTC fast memory first, DRAM if not
    const size_t stack = 3584;
    StackType_t *st = heap_caps_malloc(stack, MALLOC_CAP_RTCRAM);
    StaticTask_t *tcb = heap_caps_malloc(sizeof(StaticTask_t), MALLOC_CAP_RTCRAM);
    if (!st) st = heap_caps_malloc(stack, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (!tcb) tcb = heap_caps_malloc(sizeof(StaticTask_t), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (st && tcb && s_call && s_go && s_done) s_task = xTaskCreateStaticPinnedToCore(store_task, "store", stack, NULL, 5, st, tcb, 0);
    if (!s_task) {
        ESP_LOGE(TAG, "no memory for its task");
        return false;
    }
    s_ok = run(&(job_t){.op = OP_MOUNT});
    return s_ok;
}

bool store_ok(void) { return s_ok; }

bool store_space(uint32_t *total, uint32_t *free_b)
{
    return run(&(job_t){.op = OP_SPACE, .a = total, .b = free_b});
}

void *store_read_file(const char *path, size_t max, size_t *len)
{
    size_t l = 0;
    void *p = (void *)run(&(job_t){.op = OP_READ, .path = path, .max = max, .out_len = &l});
    if (p && len) *len = l;
    return p;
}

bool store_write_file(const char *path, const void *data, size_t len)
{
    return run(&(job_t){.op = OP_WRITE, .path = path, .data = data, .len = len});
}

int store_list_names(const char *path, char names[][16], int max)
{
    return run(&(job_t){.op = OP_LIST, .path = path, .names = names, .n = max});
}

uint32_t store_size(const char *path) { return run(&(job_t){.op = OP_SIZE, .path = path}); }

bool store_remove_dir(const char *path) { return run(&(job_t){.op = OP_RMDIR, .path = path}); }

bool store_stream_begin(const char *path) { return run(&(job_t){.op = OP_SBEGIN, .path = path}); }

bool store_stream_write(const void *data, size_t len) { return run(&(job_t){.op = OP_SWRITE, .data = data, .len = len}); }

bool store_stream_end(bool keep) { return run(&(job_t){.op = OP_SEND, .n = keep}); }
