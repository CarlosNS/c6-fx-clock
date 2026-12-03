#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// The screens of "Actualizar por WiFi" (update.c, UPDATE boot): joining a network (the saved one, or one
// picked from the list with the password typed on an on-screen keyboard), questions and results. Every
// screen gives up after two minutes without a touch and the watch goes back to normal use.

// Joins a network: the saved one first, else the list. A network typed here is saved once it works.
// false: the person gave up.
bool updui_connect(void);
// A question or a result over the night sea: 0 nobody answered within timeout_ms (0 = the idle limit),
// 1 no, 2 yes. no may be NULL (a single button).
int updui_ask(const char *title, const char *body, const char *no, const char *yes, int yes_kind, uint32_t timeout_ms);
// The new version on offer, with the battery check (at least 30 % or the cable). true: install it.
bool updui_offer(const char *running, const char *version, size_t size);
