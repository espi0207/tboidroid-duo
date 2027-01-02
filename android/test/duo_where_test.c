/* TboiDroid Duo, Copyright (C) 2026 espi0207 <https://github.com/espi0207/tboidroid-duo>
 * SPDX-License-Identifier: GPL-3.0-only
 * The way back through a stack, out of its words: the calls, and only them. */
#include "duo_where.h"
#include <string.h>
#include <stdlib.h>
static char said[8000]; static void say(const char *s) { strcat(said, s); strcat(said, "\n"); }
int main(void) {
  static uint8_t t[256]; uint32_t lo = 0x401000u, w[300]; memset(t, 0x90, sizeof t); memset(w, 0, sizeof w);
  t[0x20] = 0xe8; t[0x40] = 0xff; t[0x41] = 0x15; t[0x60] = 0xff; t[0x61] = 0xd0; t[0x70] = 0xff; t[0x71] = 0x52; t[0x72] = 0x18;
  w[0] = lo + 0x25u; w[1] = lo + 0x46u; w[2] = lo + 0x62u; w[3] = lo + 0x73u; w[4] = lo + 0x90u; w[5] = lo + 1u; w[6] = lo + 256u; w[299] = lo + 0x25u;
  duo_where(w, 300, 0x1000u, t, lo, lo + 256u, say);
  int ok = strstr(said, " +0:00401025 +4:00401046 +8:00401062 +c:00401073 +4ac:00401025\n") == said && strstr(said, "\n 00001000 00401025 00401046") != NULL;
  memset(said, 0, sizeof said); for (int i = 0; i < 300; ++i) w[i] = lo + 0x25u; duo_where(w, 300, 0x1000u, t, lo, lo + 256u, say);
  int all = 0; for (char *p = said; (p = strchr(p, '+')); ++p) ++all;
  if (!ok || all != 300) { printf("BAD  where the game was (%d, %d)\n", ok, all); return 1; }
  puts("good  where the game was, out of its stack"); return 0;
}
