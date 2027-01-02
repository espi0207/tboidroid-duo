/* SPDX-License-Identifier: GPL-3.0-only
 * duo_lua_refs.h with the game's own Lua: what is kept from before the mods are read again must not touch what is kept after. */
#include <stdio.h>
#include <stdlib.h>
#include "lualib.h"
#include "lauxlib.h"
#include "../duo_lua_refs.h"
static int bad, n;
static void ok(const char *what, int is) { ++n; if (!is) { ++bad; printf("BAD  %s\n", what); } }
static int keep(lua_State *L, int i) { lua_newtable(L); lua_pushinteger(L, i); lua_setfield(L, -2, "i"); return duo_ref(L, LUA_REGISTRYINDEX); }
static int is(lua_State *L, int ref, int i) { int top = lua_gettop(L), r = duo_rawgeti(L, LUA_REGISTRYINDEX, ref) == LUA_TTABLE && lua_getfield(L, -1, "i") == LUA_TNUMBER && lua_tointeger(L, -1) == i; lua_settop(L, top); return r; }
int main(void) {
  duo_refs_reset(); lua_State *L = luaL_newstate(), *p = luaL_newstate(); int a[60], b[60], c[90];
  /* until they are read again, the same numbers as always */
  int same = 1; for (int i = 0; i < 60; ++i) { lua_newtable(p); int q = luaL_ref(p, LUA_REGISTRYINDEX); a[i] = keep(L, i); same &= a[i] == q; } ok("the first time, the numbers are Lua's own", same);
  duo_unref(L, LUA_REGISTRYINDEX, a[7]); luaL_unref(p, LUA_REGISTRYINDEX, a[7]); lua_newtable(p); ok("a place left is used again, as in Lua", keep(L, 7) == luaL_ref(p, LUA_REGISTRYINDEX)); lua_close(p);
  ok("nil has no place", (lua_pushnil(L), duo_ref(L, LUA_REGISTRYINDEX)) == LUA_REFNIL); duo_unref(L, LUA_REGISTRYINDEX, LUA_NOREF); duo_unref(L, LUA_REGISTRYINDEX, LUA_REFNIL);
  ok("and nothing is old", !duo_ref_old(a[3]) && !duo_ref_old(LUA_NOREF) && !duo_ref_old(LUA_REFNIL));
  /* read again, with 60 creatures of the game before still there. They are cleaned away later, in the middle of what is new */
  for (int times = 0; times < 3; ++times) {
    lua_close(L); duo_refs_closed(); L = luaL_newstate(); int all = 1, no = 1;
    for (int i = 0; i < 60; ++i) { b[i] = keep(L, 100 + i); all &= duo_ref_old(a[i]) && !duo_ref_old(b[i]) && b[i] != a[i]; } ok("what is kept after is told from what was kept before", all);
    for (int i = 0; i < 60; ++i) duo_unref(L, LUA_REGISTRYINDEX, a[i]);
    for (int i = 0; i < 90; ++i) c[i] = keep(L, 1000 + i);
    all = 1; for (int i = 0; i < 60; ++i) all &= is(L, b[i], 100 + i); for (int i = 0; i < 90; ++i) all &= is(L, c[i], 1000 + i); ok("everyone finds their own", all);
    for (int i = 0; i < 60; ++i) { duo_rawgeti(L, LUA_REGISTRYINDEX, a[i]); no &= lua_isnil(L, -1); lua_pop(L, 1); } ok("the old ones find nothing", no);
    ok("Lua's own places are still there", duo_rawgeti(L, LUA_REGISTRYINDEX, LUA_RIDX_GLOBALS) == LUA_TTABLE && duo_rawgeti(L, LUA_REGISTRYINDEX, LUA_RIDX_MAINTHREAD) == LUA_TTHREAD); lua_settop(L, 0);
    lua_newtable(L); lua_pushinteger(L, 5); lua_rawseti(L, 1, 3); ok("other tables are not touched", duo_rawgeti(L, 1, 3) == LUA_TNUMBER); lua_settop(L, 0);
    for (int i = 0; i < 60; ++i) a[i] = b[i];
  }
  /* none and nil are always the same, at any time: the game compares them with -1. And a number is kept in 32 bits, and handed back made longer with its sign */
  int none = 1, fits = 1, own = 1, old = duo_ref(L, (lua_newtable(L), LUA_REGISTRYINDEX));
  for (int k = 0; k < 1300; ++k) {
    lua_close(L); duo_refs_closed(); L = luaL_newstate(); lua_pushnil(L); none &= duo_ref(L, LUA_REGISTRYINDEX) == LUA_REFNIL && !duo_ref_old(LUA_REFNIL) && !duo_ref_old(LUA_NOREF) && !duo_ref_old(0);
    int r = keep(L, k), q = keep(L, k + 1); fits &= r > LUA_RIDX_LAST && q > r && (long long)(int)(unsigned)q == q && duo_refs_from + (long long)DUO_REFS_STEP - 1 <= 0x7fffffffLL; own &= is(L, r, k) && is(L, q, k + 1) && duo_ref_old(old);
    duo_unref(L, LUA_REGISTRYINDEX, old); duo_unref(L, LUA_REGISTRYINDEX, LUA_NOREF); duo_unref(L, LUA_REGISTRYINDEX, LUA_REFNIL); own &= is(L, r, k) && is(L, q, k + 1);
    none &= duo_rawgeti(L, LUA_REGISTRYINDEX, LUA_REFNIL) == LUA_TNIL && duo_rawgeti(L, LUA_REGISTRYINDEX, LUA_NOREF) == LUA_TNIL; lua_settop(L, 0); old = r;
  }
  ok("none and nil stay as they are", none); ok("the numbers fit where the game keeps them", fits); ok("1300 times in a row, everyone their own", own);
  lua_close(L); printf(bad ? "%d of %d BAD\n" : "good: %d\n", bad ? bad : n, n); return bad != 0;
}
