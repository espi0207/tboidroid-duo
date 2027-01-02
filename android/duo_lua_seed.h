/* TboiDroid Duo, Copyright (C) 2026 espi0207 <https://github.com/espi0207/tboidroid-duo>
 * SPDX-License-Identifier: GPL-3.0-only */
/* Lua's own lstate.c is compiled with this in front of it. The order in which pairs() goes through a table comes from a seed
 * that is another one each time: to play with others who have mods too, it has to be the same for all (duo_same.h). */
#ifndef DUO_LUA_SEED_H
#define DUO_LUA_SEED_H
#include <time.h>
int duo_mods_wanted(void);
#define luai_makeseed() (unsigned int)time(NULL); if (duo_mods_wanted()) return 0x15aac0deu
#endif
