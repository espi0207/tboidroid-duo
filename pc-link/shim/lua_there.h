/* TboiDroid Duo, Copyright (C) 2026 espi0207 <https://github.com/espi0207/tboidroid-duo>
 * SPDX-License-Identifier: GPL-3.0-only */
/* duo_same.h uses Lua: here it is the game's own Lua5.3.3r.dll, already loaded. */
#include <windows.h>
#include "lua.h"
#include "lauxlib.h"
static void *lua_there(const char *n) { return (void *)GetProcAddress(GetModuleHandleA("Lua5.3.3r.dll"), n); }
#define THERE(f) ((__typeof__(&f))lua_there(#f))
#define lua_callk THERE(lua_callk)
#define lua_pushvalue THERE(lua_pushvalue)
#define lua_rotate THERE(lua_rotate)
#define lua_getstack THERE(lua_getstack)
#define lua_getinfo THERE(lua_getinfo)
#define lua_pushlstring THERE(lua_pushlstring)
#define lua_checkstack THERE(lua_checkstack)
#define lua_gettop THERE(lua_gettop)
#define lua_settop THERE(lua_settop)
#define luaL_loadbufferx THERE(luaL_loadbufferx)
#define lua_pcallk THERE(lua_pcallk)
#define lua_pushboolean THERE(lua_pushboolean)
#define lua_pushcclosure THERE(lua_pushcclosure)
#define lua_pushinteger THERE(lua_pushinteger)
#define lua_rawgetp THERE(lua_rawgetp)
#define lua_rawsetp THERE(lua_rawsetp)
#define lua_tolstring THERE(lua_tolstring)
#define lua_rawgeti THERE(lua_rawgeti)
#define luaL_ref THERE(luaL_ref)
#define luaL_unref THERE(luaL_unref)
#define lua_pushnil THERE(lua_pushnil)
#define lua_close THERE(lua_close)
