/* TboiDroid Duo, Copyright (C) 2026 espi0207 <https://github.com/espi0207/tboidroid-duo>
 * SPDX-License-Identifier: GPL-3.0-only
 * Where the game was when it gives up: what lies on its stack that is the address after a call, and the words nearest the
 * top. The game's own check of its stack ends in a routine that says nothing. */
#ifndef DUO_WHERE_H
#define DUO_WHERE_H
#include <stdint.h>
#include <stdio.h>
/* c: right after a call instruction? at least 7 bytes before it can be read */
static int duo_after_call(const uint8_t *c) {
  return c[-5] == 0xe8u || (c[-2] == 0xffu && (c[-1] & 0x38u) == 0x10u) || (c[-3] == 0xffu && (c[-2] & 0x38u) == 0x10u && (c[-2] >> 6) == 1u) ||
         (c[-6] == 0xffu && (c[-5] & 0x38u) == 0x10u) || (c[-4] == 0xffu && c[-3] == 0x54u);
}
/* w: n words of the stack from address at; text: the game's code from lo to hi. Lines of out, each given to say */
static void duo_where(const uint32_t *w, unsigned n, uint32_t at, const uint8_t *text, uint32_t lo, uint32_t hi, void (*say)(const char *)) {
  char o[400]; int k = 0; unsigned i;
  for (i = 0; i < n; ++i) {
    if (w[i] < lo + 7u || w[i] >= hi || !duo_after_call(text + (w[i] - lo))) continue;
    k += snprintf(o + k, sizeof o - (size_t)k, " +%x:%08x", i * 4u, w[i]); if (k > 340) { say(o); k = 0; }
  }
  if (k) say(o);
  for (i = 0; i < n && i < 128u; i += 8u) {
    k = snprintf(o, sizeof o, " %08x", at + i * 4u); for (unsigned j = i; j < i + 8u && j < n; ++j) k += snprintf(o + k, sizeof o - (size_t)k, " %08x", w[j]);
    say(o);
  }
}
#endif
