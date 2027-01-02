/* TboiDroid Duo, Copyright (C) 2026 espi0207 <https://github.com/espi0207/tboidroid-duo>
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * Playing together with mods: when the mods are read again.
 *
 * A mod picks things while it is being read, and goes on with what it had from the games before: another in each device, and
 * the games go apart. So in a room with mods they are read again (the game has an order for it, luarst) before each of its games,
 * and once more on leaving it, so that nothing of the room stays in the player's own games. It is only done in the menu. */
#ifndef DUO_AGAIN_H
#define DUO_AGAIN_H
typedef struct { unsigned long long of; int played; } duo_again;       /* the room the mods were read for, and whether they have been played with since */
/* match: the room, if it is one with mods, or 0. playing: there is a game with others. menu: the game is in its menu. Not 0: read them again, now. */
static int duo_again_now(duo_again *a, unsigned long long match, int playing, int menu) {
  if (playing) { a->played = 1; return 0; }
  if (!menu || (match == a->of && !(match && a->played))) return 0;
  a->of = match; a->played = 0; return 1;
}
#endif
