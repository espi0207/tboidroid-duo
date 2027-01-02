/* TboiDroid Duo, Copyright (C) 2026 espi0207 <https://github.com/espi0207/tboidroid-duo>
 * SPDX-License-Identifier: GPL-3.0-only */
/* Playing together with mods: duo_same.h goes into the game's Lua, if the player has asked for it. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "duo_same.h"
int duo_mods_wanted(void);
void isaac_log(const char *f, ...);
/* The game is about to read a script: the first of a mod comes after all of its own. */
void duo_same_before(lua_State *L, const char *chunk) {
  if (!duo_mods_wanted() || !chunk) return;
  if (getenv("DUO_CHUNKS")) isaac_log("[mods] script %.90s", chunk);
  if ((strstr(chunk, "mods/") || strstr(chunk, "mods\\")) && duo_same_in(L)) isaac_log("[mods] the same game for all");
}
#ifdef LINK_LUA                                            /* the link for Windows: the game's Lua is a library, and is told here */
#include "duo_lua_refs.h"
int __cdecl link_ref(lua_State *L, int t) { return duo_ref(L, t); }
void __cdecl link_unref(lua_State *L, int t, int ref) { duo_unref(L, t, ref); }
int __cdecl link_rawgeti(lua_State *L, int t, lua_Integer n) { return duo_rawgeti(L, t, n); }
void __cdecl link_close(lua_State *L) { lua_close(L); duo_refs_closed(); }
int link_ref_old(int ref) { return duo_ref_old(ref); }
#endif
