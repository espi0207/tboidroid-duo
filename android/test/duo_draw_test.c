/* TboiDroid Duo, Copyright (C) 2026 espi0207 <https://github.com/espi0207/tboidroid-duo>
 * SPDX-License-Identifier: GPL-3.0-only */
#include <stdio.h>
#include "../duo_draw.h"
static int bad, n;
static void ok(const char *what, int yes) { ++n; if (!yes) { ++bad; printf("BAD  %s\n", what); } }
int main(void) {
  duo_draw a = {0}, b = {0}; int da = 0, db = 0; double t = 0;
  for (int i = 0; i < 50; ++i) ok("alone, or without mods, always", duo_draw_now(&a, t += 1, 0, 7));
  /* two devices, the same steps; the second waits for the other's buttons now and then, and goes round without a step */
  for (long long f = 1; f <= 600; ++f) { da += duo_draw_now(&a, t += 16, 2, f); for (int k = 0; k <= f % 5; ++k) db += duo_draw_now(&b, t += 3, 2, f); }
  ok("one drawing for each step", da == 600); ok("in both", db == 600);
  /* the other does not answer: the game has things to say, and has to be seen */
  ok("the step", duo_draw_now(&a, 100000, 2, 700)); ok("not yet", !duo_draw_now(&a, 100100, 2, 700) && !duo_draw_now(&a, 100900, 2, 700)); ok("a long wait is drawn, and the mods do not hear of it", duo_draw_now(&a, 101000, 2, 700) == 2 && duo_draw_now(&a, 101016, 2, 700) == 2);
  ok("and then it goes on", duo_draw_now(&a, 101032, 2, 701) == 1 && !duo_draw_now(&a, 101040, 2, 701));
  duo_draw_now(&a, 101050, 0, 0); ok("another game in the same step", duo_draw_now(&a, 101060, 2, 701) == 1);
  /* what the mods have asked to hear of: put away for that drawing, and back before anything else */
  { unsigned heard[4] = {2, 0x80000001u, 7, 9}, other[4] = {1, 1, 1, 1}; duo_hush h = {0};
    duo_hush_off(&h, heard); ok("nothing was put away", heard[0] == 2 && heard[2] == 7);
    duo_hush_on(&h, heard); ok("they do not hear", !heard[0] && !heard[1] && !heard[2]); ok("what comes after is not theirs", heard[3] == 9);
    duo_hush_on(&h, heard); duo_hush_off(&h, heard); ok("twice, and it is all back", heard[0] == 2 && heard[1] == 0x80000001u && heard[2] == 7);
    duo_hush_off(&h, heard); ok("once is enough", heard[0] == 2);
    duo_hush_on(&h, heard); duo_hush_off(&h, other); ok("another list, of mods read again: it is left as it is", other[0] == 1 && other[2] == 1);
    duo_hush_on(&h, 0); duo_hush_off(&h, 0); ok("no list, no mods", 1); }
  /* 30 steps a second: a turn with a step (it and its drawing cost `cost`) and one without (2 ms), which waits only for what is left */
  { static const struct { double cost, most, least; const char *what; } T[] = {{8, 30.1, 29.9, "a quick device is not faster than the game"}, {25, 30.1, 29.9, "a turn that is late takes from the next one"},
      {30, 30.1, 29.9, "just in time"}, {50, 19.4, 19.1, "too slow: nothing is waited for"}};
    for (int i = 0; i < 4; ++i) { duo_pace p = {0}; double t = 1000; int steps = 0;
      for (; t < 11000; ++steps) { duo_pace_step(&p, t); t += T[i].cost; t += 2; t += duo_pace_left(&p, t); }
      ok(T[i].what, steps / 10.0 <= T[i].most && steps / 10.0 >= T[i].least); if (steps / 10.0 > T[i].most || steps / 10.0 < T[i].least) printf("     %.1f a second\n", steps / 10.0); }
    /* one slow step in ten is made up for, a long halt is not */
    duo_pace p = {0}; double t = 1000; int steps = 0; for (; t < 11000; ++steps) { duo_pace_step(&p, t); t += steps % 10 ? 15 : 38; t += 2; t += duo_pace_left(&p, t); } ok("a slow one now and then is not noticed", steps >= 299 && steps <= 301);
    duo_pace_step(&p, t); t += 3000; duo_pace_step(&p, t); ok("after a halt it does not run to catch up", duo_pace_left(&p, t) >= 25);
    ok("waiting for the others it looks again soon", duo_pace_left(&p, t + 500) == 1); duo_pace q = {0}; ok("before any step", duo_pace_left(&q, 77) == 1); }
  printf("%s  one drawing for each step: %d checks\n", bad ? "BAD" : "good", n); return bad != 0;
}
