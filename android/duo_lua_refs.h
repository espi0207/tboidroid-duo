/* TboiDroid Duo, Copyright (C) 2026 espi0207 <https://github.com/espi0207/tboidroid-duo>
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * What the game keeps in Lua by number, when the mods are read again.
 *
 * To read the mods again the game closes Lua and opens another. But each creature keeps the number of its data (Entity:GetData), and
 * those of the game just played may still be there: when they are cleaned away, they give back their number to the new Lua, where it
 * is of something else. Two then share a place, and a mod finds a number or a "true" where it had its table. So the numbers of each
 * Lua are told apart, and one of a Lua that is gone does nothing. Until the mods are read again they are Lua's own numbers. */
#ifndef DUO_LUA_REFS_H
#define DUO_LUA_REFS_H
#include "lua.h"
#include "lauxlib.h"
#define DUO_REFS_STEP (1 << 22)                     /* four million at once, and 511 times: then it starts over */
static int duo_refs_from;                           /* the first number of the Lua there is now */
static void duo_refs_reset(void) { duo_refs_from = 0; }
static void duo_refs_closed(void) { duo_refs_from = duo_refs_from / DUO_REFS_STEP >= 510 ? DUO_REFS_STEP : duo_refs_from + DUO_REFS_STEP; }
static int duo_ref_old(int ref) { return ref > 0 && (ref < duo_refs_from || ref - duo_refs_from >= DUO_REFS_STEP); }
static int duo_ref(lua_State *L, int t) { int r = luaL_ref(L, t); return t == LUA_REGISTRYINDEX && r > 0 ? r + duo_refs_from : r; }
/* L may be of the Lua that is gone: with an old number it is not looked at */
static void duo_unref(lua_State *L, int t, int ref) {
  if (t == LUA_REGISTRYINDEX && ref > 0) { if (duo_ref_old(ref)) return; ref -= duo_refs_from; }
  luaL_unref(L, t, ref);
}
static int duo_rawgeti(lua_State *L, int t, lua_Integer n) {
  if (t == LUA_REGISTRYINDEX && n > LUA_RIDX_LAST && n <= 0x7fffffff && duo_refs_from) { if (duo_ref_old((int)n)) { lua_pushnil(L); return LUA_TNIL; } n -= duo_refs_from; }
  return lua_rawgeti(L, t, n);
}
#endif
