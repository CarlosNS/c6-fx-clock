// The last crash, kept across the restart it causes. A panic prints its backtrace on the serial console
// only, where nobody is usually listening, so the panic handler is wrapped (-Wl,--wrap, CMakeLists.txt)
// to note first which task it was, the reason (or the abort message: a failed assert, a stack overflow)
// and the backtrace's addresses, in RTC memory that a restart keeps; only a power cut clears it. The
// next boot logs it and the console's "why" prints it. Turn the addresses into functions with the ELF of
// that same build: xtensa-esp32s3-elf-addr2line -pfiaC -e firmware.elf 0x4201... 0x4037...
#include "crash.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "esp_attr.h"
#include "esp_cpu_utils.h"
#include "esp_debug_helpers.h"
#include "esp_log.h"
#include "esp_private/panic_internal.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/xtensa_context.h"

#define MAGIC 0x43524153u  // "CRAS"
#define DEPTH 12

typedef struct {
    uint32_t magic, count;  // count: crashes since the last power cut
    uint32_t pc[DEPTH], excvaddr;
    uint8_t n, core, reported;
    char task[16];
    char why[100];
} crash_t;

static RTC_NOINIT_ATTR crash_t s_crash;
static const char *TAG = "crash";

void __real_esp_panic_handler(panic_info_t *info);

void __wrap_esp_panic_handler(panic_info_t *info)
{
    crash_t *c = &s_crash;
    c->count = c->magic == MAGIC ? c->count + 1 : 1;
    c->magic = MAGIC;
    c->reported = 0;
    c->core = info->core;
    TaskHandle_t t = xTaskGetCurrentTaskHandleForCore(info->core);
    const char *name = t ? pcTaskGetName(t) : NULL;
    strlcpy(c->task, name ? name : "?", sizeof(c->task));
    const char *why = g_panic_abort && g_panic_abort_details ? g_panic_abort_details : info->reason;
    strlcpy(c->why, why ? why : "?", sizeof(c->why));
    c->n = 0;
    c->excvaddr = 0;
    const XtExcFrame *xf = info->frame;
    if (xf) {
        c->excvaddr = xf->excvaddr;
        esp_backtrace_frame_t f = {.pc = xf->pc, .sp = xf->a1, .next_pc = xf->a0, .exc_frame = xf};
        c->pc[c->n++] = esp_cpu_process_stack_pc(f.pc);
        while (c->n < DEPTH && f.next_pc && esp_backtrace_get_next_frame(&f)) c->pc[c->n++] = esp_cpu_process_stack_pc(f.pc);
    }
    __real_esp_panic_handler(info);
}

void crash_init(void)
{
    if (esp_reset_reason() == ESP_RST_POWERON) memset(&s_crash, 0, sizeof(s_crash));
    if (s_crash.magic != MAGIC || s_crash.n > DEPTH) {
        memset(&s_crash, 0, sizeof(s_crash));
        return;
    }
    s_crash.task[sizeof(s_crash.task) - 1] = s_crash.why[sizeof(s_crash.why) - 1] = 0;
    if (!s_crash.reported) {
        char buf[300];
        crash_describe(buf, sizeof(buf));
        ESP_LOGE(TAG, "%s", buf);
        s_crash.reported = 1;
    }
}

size_t crash_describe(char *buf, size_t size)
{
    if (s_crash.magic != MAGIC) return snprintf(buf, size, "crash: none since the last power cut");
    int n = snprintf(buf, size, "crash: %lu since the last power cut; last in task %s (core %u): %s; excvaddr 0x%08lx; backtrace",
                     (unsigned long)s_crash.count, s_crash.task, s_crash.core, s_crash.why, (unsigned long)s_crash.excvaddr);
    for (int i = 0; i < s_crash.n && n > 0 && (size_t)n < size; i++)
        n += snprintf(buf + n, size - n, " 0x%08lx", (unsigned long)s_crash.pc[i]);
    return n;
}

void crash_stacks(void)
{
    static const char *const NAMES[] = {"main", "store", "custload", "custmig", "thumbs", "ble_worker", "lcd_send",
                                        "audio", "voice", "kaleido", "sd_check", "nimble_host", "btController", "ipc0", "ipc1"};
    for (size_t i = 0; i < sizeof(NAMES) / sizeof(NAMES[0]); i++) {
        TaskHandle_t t = xTaskGetHandle(NAMES[i]);
        if (t) printf("stacks: %-12s %u bytes never used\n", NAMES[i], (unsigned)uxTaskGetStackHighWaterMark(t));
    }
}
