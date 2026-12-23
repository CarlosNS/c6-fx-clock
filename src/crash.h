// The last crash, kept across the restart it causes (crash.c): which task, why and the backtrace.
#pragma once
#include <stdbool.h>
#include <stddef.h>

void crash_init(void);                   // at boot: logs the crash the watch restarted from, if any
size_t crash_describe(char *buf, size_t size);  // "crash: ..." (or "crash: none"), for the console
void crash_stacks(void);                 // prints how much stack each known task has never used
