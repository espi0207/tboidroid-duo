/* SPDX-License-Identifier: GPL-3.0-only
 * duo_again.h: the mods are read again before each game of a room with mods, and on leaving it; never otherwise. */
#include <stdio.h>
#include "../duo_again.h"
static int bad, n;
static void ok(const char *what, int is) { ++n; if (!is) { ++bad; printf("BAD  %s\n", what); } }
int main(void) {
  duo_again a = {0, 0};
  ok("alone, nothing", !duo_again_now(&a, 0, 0, 1) && !duo_again_now(&a, 0, 0, 0) && !duo_again_now(&a, 0, 0, 1));
  ok("a room without mods, nothing", !duo_again_now(&a, 0, 1, 0) && !duo_again_now(&a, 0, 0, 1) && !duo_again_now(&a, 0, 0, 1));
  ok("into a room with mods", duo_again_now(&a, 7, 0, 1)); ok("once", !duo_again_now(&a, 7, 0, 1) && !duo_again_now(&a, 7, 0, 1));
  ok("not in the game", !duo_again_now(&a, 7, 1, 0) && !duo_again_now(&a, 7, 1, 1)); ok("nor when the others go and one goes on", !duo_again_now(&a, 7, 0, 0) && !duo_again_now(&a, 0, 0, 0));
  ok("back in the room, for the next", duo_again_now(&a, 7, 0, 1)); ok("once more", !duo_again_now(&a, 7, 0, 1));
  ok("out of it", duo_again_now(&a, 0, 0, 1)); ok("and that is all", !duo_again_now(&a, 0, 0, 1));
  duo_again_now(&a, 8, 0, 1); ok("straight to another", duo_again_now(&a, 9, 0, 1)); duo_again_now(&a, 9, 1, 0);
  ok("out from the game itself", duo_again_now(&a, 0, 0, 1) && !duo_again_now(&a, 0, 0, 1));
  printf("%s  the mods read again: %d checks\n", bad ? "BAD" : "good", n); return bad != 0;
}
