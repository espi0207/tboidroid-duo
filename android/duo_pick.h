/* TboiDroid Duo, Copyright (C) 2026 espi0207 <https://github.com/espi0207/tboidroid-duo>
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * Playing together with mods: their characters, in the room. The game keeps them after its own 18 places, and the room knows how to
 * begin with them, but its arrows stop at its own. Here they go on. */
#ifndef DUO_PICK_H
#define DUO_PICK_H
#include <stdint.h>
#include <string.h>
enum { PICK_OWN = 18, PICK_MOST = 255 };                   /* a place is told to the others in one byte, and 255 is taken as going back from 0 */
/* pairs: for each character of the mods, its number and that of its tainted one (not over 0: there is none) */
static int duo_pick_there(const int32_t *pairs, int many, int place, int tainted) {
  int i = place - PICK_OWN; return i >= 0 && i < many && place < PICK_MOST && pairs[2 * i + (tainted != 0)] > 0;
}
/* the place after this one, one way or the other. Of the game's own, the game says next whether it can be chosen, and if not asks again. */
static int duo_pick_next(const int32_t *pairs, int many, int place, int way, int tainted) {
  int all = PICK_OWN + many, from = place; if (all > PICK_MOST) all = PICK_MOST;
  way = way < 0 ? -1 : 1;
  if (place < 0 || place >= all) return 0;
  do { place += way; if (place < 0) place = all - 1; if (place >= all) place = 0; }
  while (place >= PICK_OWN && place != from && !duo_pick_there(pairs, many, place, tainted));
  return place;
}
static int duo_pick_any(const int32_t *pairs, int many) { for (int i = 0; i < many && PICK_OWN + i < PICK_MOST; ++i) if (pairs[2 * i + 1] > 0) return 1; return 0; }
/* the place of a character by its number, and whether it is its tainted one; 0 if it is not of the mods */
static int duo_pick_place(const int32_t *pairs, int many, int32_t who, int *tainted) {
  if (who > 0) for (int i = 0; i < 2 * many && PICK_OWN + i / 2 < PICK_MOST; ++i) if (pairs[i] == who) { *tainted = i & 1; return PICK_OWN + i / 2; }
  return 0;
}
/* The name of a mod's character, for a card where 12 letters fit. 0 if there is none to show: empty, or a key of the game's own texts. */
#define PICK_UNSEEN(c) ((c)[0] == '\xe2' && (c)[1] == '\x80' && (c)[2] >= '\x8b' && (c)[2] <= '\x8f')      /* letters of no width: some mods tell their Isaac from the game's by one */
static int duo_pick_name(char *out, const char *name, int tainted) {
  enum { FIT = 12 }; int n = 0, k = 0, cut; if (!name || !name[0] || name[0] == '#') return 0;
  while (PICK_UNSEEN(name)) name += 3;
  if (!name[0]) return 0;
  if (tainted && !strncmp(name, "Tainted ", 8) && name[8]) name += 8;      /* many are called so: with the T. it would be said twice, and the name cut */
  if (tainted) { out[k++] = 'T'; out[k++] = '.'; out[k++] = ' '; }
  for (const char *c = name; *c; ++c) if (PICK_UNSEEN(c)) c += 2; else n += (*c & 0xc0) != 0x80;
  cut = n > FIT - k; n = cut ? FIT - k - 2 : n;
  for (; *name && (n > 0 || (*name & 0xc0) == 0x80) && k < 56; ++name) { if (PICK_UNSEEN(name)) { name += 2; continue; } if ((*name & 0xc0) != 0x80) --n; out[k++] = *name; }
  if (cut) { out[k++] = '.'; out[k++] = '.'; }
  out[k] = 0; return 1;
}
#endif
