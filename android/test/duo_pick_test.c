/* TboiDroid Duo, Copyright (C) 2026 espi0207 <https://github.com/espi0207/tboidroid-duo>
 * SPDX-License-Identifier: GPL-3.0-only */
#include <stdio.h>
#include <string.h>
#include "../duo_pick.h"
static int bad, n;
static void ok(const char *what, int yes) { ++n; if (!yes) { ++bad; printf("BAD  %s\n", what); } }
int main(void) {
  static const int32_t P[] = {41, 42, 43, -1, 44, 45}; static int32_t many[2 * 400]; for (int i = 0; i < 800; ++i) many[i] = 41 + i;
  for (int k = 0; k < 18; ++k) { ok("without mods, as the game", duo_pick_next(0, 0, k, 1, 0) == (k + 1) % 18); ok("and back", duo_pick_next(0, 0, k, -1, 1) == (k + 17) % 18); }
  ok("after the last of its own, the first of the mods", duo_pick_next(P, 3, 17, 1, 0) == 18); ok("on", duo_pick_next(P, 3, 18, 1, 0) == 19);
  ok("round", duo_pick_next(P, 3, 20, 1, 0) == 0); ok("back from the first", duo_pick_next(P, 3, 0, -1, 0) == 20); ok("back to its own", duo_pick_next(P, 3, 18, -1, 0) == 17);
  ok("tainted, those who have it", duo_pick_next(P, 3, 18, 1, 1) == 20 && duo_pick_next(P, 3, 20, -1, 1) == 18);
  ok("there", duo_pick_there(P, 3, 19, 0) && !duo_pick_there(P, 3, 19, 1) && !duo_pick_there(P, 3, 21, 0) && !duo_pick_there(P, 3, 17, 0));
  ok("only one, and not tainted", duo_pick_next(P + 2, 1, 18, 1, 1) == 0 && duo_pick_next(P + 2, 1, 17, 1, 1) == 0);
  ok("too many for a byte", duo_pick_next(many, 400, 254, 1, 0) == 0 && duo_pick_next(many, 400, 0, -1, 0) == 254);
  ok("a place that is not", duo_pick_next(P, 3, 200, 1, 0) == 0); int k = 0, c = 0; do { k = duo_pick_next(P, 3, k, 1, 0); ++c; } while (k && c < 99); ok("all of them, once", c == 21);
  int t = 9; ok("back to its place", duo_pick_place(P, 3, 43, &t) == 19 && !t && duo_pick_place(P, 3, 45, &t) == 20 && t == 1);
  ok("not of the mods", !duo_pick_place(P, 3, 7, &t) && !duo_pick_place(P, 3, -1, &t) && !duo_pick_place(0, 0, 41, &t) && !duo_pick_place(many, 400, 40 + 2 * 240, &t));
  ok("some tainted", duo_pick_any(P, 3) && !duo_pick_any(P + 2, 1) && !duo_pick_any(0, 0));
  char b[64]; ok("a name", duo_pick_name(b, "Noah", 0) && !strcmp(b, "Noah")); ok("tainted", duo_pick_name(b, "Miku", 1) && !strcmp(b, "T. Miku"));
  ok("its name already says it", duo_pick_name(b, "Tainted Nemesis", 1) && !strcmp(b, "T. Nemesis") && duo_pick_name(b, "\xe2\x80\x8bTainted Mei", 1) && !strcmp(b, "T. Mei"));
  ok("only if something is left, and only for the tainted", duo_pick_name(b, "Tainted ", 1) && !strcmp(b, "T. Tainted ") && duo_pick_name(b, "Tainted Mei", 0) && !strcmp(b, "Tainted Mei"));
  ok("just fits", duo_pick_name(b, "abcdefghijkl", 0) && !strcmp(b, "abcdefghijkl")); ok("too long", duo_pick_name(b, "The King in Yellow", 0) && !strcmp(b, "The King i.."));
  ok("letters of several bytes are not cut in half", duo_pick_name(b, "\xc3\xa1\xc3\xa1\xc3\xa1\xc3\xa1\xc3\xa1\xc3\xa1\xc3\xa1\xc3\xa1\xc3\xa1\xc3\xa1\xc3\xa1\xc3\xa1\xc3\xa1", 0) && strlen(b) == 22);
  ok("letters of no width", duo_pick_name(b, "\xe2\x80\x8bIsaac", 0) && !strcmp(b, "Isaac") && duo_pick_name(b, "Mi\xe2\x80\x8eku\xe2\x80\x8e", 0) && !strcmp(b, "Miku") && !duo_pick_name(b, "\xe2\x80\x8b", 0));
  ok("none", !duo_pick_name(b, "", 0) && !duo_pick_name(b, 0, 0) && !duo_pick_name(b, "#ISAAC_NAME", 0));
  memset(b, 7, sizeof b); static char l[400]; memset(l, 0x82, 399); l[0] = 'a'; duo_pick_name(b, l, 1); ok("bad letters do not run over", b[63] == 7 && b[62] == 7);
  printf("%s  the mods' characters in the room: %d checks\n", bad ? "BAD" : "good", n); return bad != 0;
}
