/* TboiDroid Duo, Copyright (C) 2026 espi0207 <https://github.com/espi0207/tboidroid-duo>
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * Playing together with mods: one drawing for each step. While a device waits for the others' buttons the game goes round without a
 * step, and draws the same again; there are mods that count drawings to know when something hits, or that put a trail where its
 * bullet was drawn, and they went apart. After a second it is drawn all the same, as the game may have something to say; but the
 * mods do not hear of that one. */
#ifndef DUO_DRAW_H
#define DUO_DRAW_H
typedef struct { int on; long long frame; double since; } duo_draw;
/* how: as duo_same_now, 0 is that nobody else is playing with mods. 0: this time there is none; 1: it is drawn; 2: without the mods */
static int duo_draw_now(duo_draw *d, double ms, int how, long long frame) {
  if (!how) { d->on = 0; return 1; }
  if (!d->on || frame != d->frame) { d->on = 1; d->frame = frame; d->since = ms; return 1; }
  return ms - d->since >= 1000.0 ? 2 : 0;
}
/* The game goes at 30 steps a second, in two turns each: one with the step and one without, which with mods draws nothing. Its own
 * limiter fills each turn up to 1/60 s, so what a step took over that was lost, and with big mods the game went at 20 or 15. Here the
 * two share the time: the turn without a step waits only for what is left, and a step up to 8 ms late is made up for. */
typedef struct { double due; int waited; } duo_pace;
static void duo_pace_step(duo_pace *p, double ms) {
  double late = p->due > 0 ? ms - p->due : 0; if (late < 0) late = 0; if (late > 8) late = 8;
  p->due = ms + 100.0 / 3.0 - late; p->waited = 0;
}
/* how long, in ms: the first time what is left, if anything is; from then on it is the others who are late, and it looks again soon */
static double duo_pace_left(duo_pace *p, double ms) {
  double left = p->due - ms; if (left > 0 && left < 34) { p->waited = 1; return left; }
  if (!p->waited && p->due > 0 && left > -100) { p->waited = 1; return 0; }
  return 1;
}
/* The game keeps a bit for each thing the mods have asked to hear of, and looks at it before it calls them: three words, `heard`.
 * Put away for a drawing without them, and back before the next step or drawing. */
typedef struct { unsigned had[3], *of; } duo_hush;
static void duo_hush_off(duo_hush *h, unsigned *heard) {
  if (h->of && h->of == heard) for (int i = 0; i < 3; ++i) heard[i] = h->had[i];
  h->of = 0;
}
static void duo_hush_on(duo_hush *h, unsigned *heard) {
  if (!heard || h->of == heard) return;
  for (int i = 0; i < 3; ++i) { h->had[i] = heard[i]; heard[i] = 0; }
  h->of = heard;
}
#endif
