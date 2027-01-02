/* TboiDroid Duo, Copyright (C) 2026 espi0207 <https://github.com/espi0207/tboidroid-duo>
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * Playing together with mods: the same game on everyone's device.
 *
 * The game sends only what each one presses, and everyone's goes through the same steps. A mod that asks for luck, for the
 * time, for what it kept or for a loose key gets something else on each device, and the games go apart. While a game with
 * others is on, those four are given here: luck and time come from the number of the step, which is the same for all (so
 * whoever went apart for a moment is back with the rest at the next one), what the mods keep begins empty and is forgotten
 * at the end (nobody's own is read or written), and keys and mouse, which the game does not share, are never pressed.
 * Alone, everything goes to the game's own functions.
 *
 * duo_same_in(L) has to run after the game's own scripts and before the first mod: mods keep these functions for themselves. */
#ifndef DUO_SAME_H
#define DUO_SAME_H
#include "lua.h"
#include "lauxlib.h"

/* 0: nobody else is playing. 1: a game with others, drawing. 2: a game with others, in one of its steps. 3: the mods are being read again for a
 * game with others (duo_again.h): what they pick then is the same for all, and what they keep is not the player's. Drawing is not only drawing: on
 * its way there the game moves the players between two steps, and mods hear of it and act. Luck there is the same for all too, apart
 * from the steps', since each device draws as often as it can. */
int duo_same_now(long long *frame, long long *match);

static const char DUO_SAME[] =
  "local now, as_c, where = ...\n"
  "local floor, tointeger, mtype = math.floor, math.tointeger, math.type\n"
  /* Luck: splitmix64, begun again at each step, and for each line of each mod that asks for it: a mod that asks once more in one of the devices, for a
     sound or for something only seen there, moves nothing of the others'. A mod that sets the seed goes on from it, from any of its lines. */
  "local random, randomseed = math.random, math.randomseed\n"
  "local luck, lines, seeds, state = { {}, {}, {} }\n"
  "local function begin(how, frame, match)\n"
  "  local l = luck[how]\n"
  "  if frame ~= l.at or match ~= l.of then l.at, l.of, l.lines, l.seeds, l.state = frame, match, {}, {}, (match * 1000003 + frame) * 0x5851F42D4C957F2D + 0x14057B7EF767814F ~ (2 - how) * 0x2127599BF4325C37 end\n"
  "  lines, seeds, state = l.lines, l.seeds, l.state\n"
  "end\n"
  "local function draw()\n"
  "  local line, mod = where()\n"
  "  local from, key = seeds, mod if not seeds[mod] then from, key = lines, line end\n"
  "  local state = (from[key] or state ~ line * 0x2545F4914F6CDD1D) + 0x9E3779B97F4A7C15\n"
  "  from[key] = state\n"
  "  local z = state\n"
  "  z = (z ~ (z >> 30)) * 0xBF58476D1CE4E5B9\n"
  "  z = (z ~ (z >> 27)) * 0x94D049BB133111EB\n"
  "  return ((z ~ (z >> 31)) >> 11) * (1.0 / 9007199254740992.0)\n"
  "end\n"
  "local function whole(x) if mtype(x) == 'integer' then return x end return mtype(x) == 'float' and tointeger(x) or nil end\n"
  "math.random = function(...)\n"
  "  local how, frame, match = now()\n"
  "  if how == 0 then return random(...) end\n"
  "  local n, lo, hi = select('#', ...), ...\n"
  "  if n == 0 then begin(how, frame, match) return draw() end\n"
  "  lo = whole(lo)\n"
  "  if n == 1 then lo, hi = 1, lo else hi = whole(hi) end\n"
  "  if n > 2 or not lo or not hi or lo > hi or (lo < 0 and hi > math.maxinteger + lo) then return random(...) end\n"   /* its own complaint */
  "  begin(how, frame, match)\n"
  "  local r = lo + floor(draw() * (hi - lo + 1.0))\n"
  "  return mtype(r) == 'integer' and r >= lo and r <= hi and r or hi\n"
  "end\n"
  "math.randomseed = function(...)\n"
  "  local how, frame, match = now()\n"
  "  local x = ...\n"
  "  if how == 0 or not mtype(x) then return randomseed(...) end\n"
  "  begin(how, frame, match) local _, mod = where() seeds[mod] = whole(x) or floor(x * 65536.0) | 0\n"
  "end\n"
  /* the game's own luck */
  "if Random then local own = Random function Random() local how, frame, match = now() if how == 0 then return own() end begin(how, frame, match) return 1 + floor(draw() * 4294967295.0) end end\n"
  "if RandomVector then local own = RandomVector function RandomVector()\n"
  "  local how, frame, match = now()\n"
  "  if how == 0 or not Vector then return own() end\n"
  "  begin(how, frame, match) return Vector.FromAngle(draw() * 360.0)\n"
  "end end\n"
  /* The generators the mods make for themselves. In place of one from before the game, or that nobody gave a seed in a step, each line that uses
     them has one of its own, begun again from the step's luck at each step; one with a seed given in a step goes on from it. Between steps
     another is used in its place, also the same for all, so what the steps will find is not spent. */
  "local M = RNG and getmetatable(RNG)\n"
  "local R, make = type(M) == 'table' and rawget(M, '__class'), type(M) == 'table' and rawget(M, '__call')\n"
  "if type(R) == 'table' and make and rawget(R, 'SetSeed') then\n"
  "  local weak = { __mode = 'k' }\n"
  "  local ours, given, drawn = setmetatable({}, weak), setmetatable({}, weak), setmetatable({}, weak)\n"
  "  local fresh, begun, between, passed = {}, {}, {}, {}\n"
  "  local seed = rawget(R, 'SetSeed')\n"
  "  M.__call = function(...)\n"
  "    local o, how, _, match = make(...), now()\n"
  "    ours[o] = true if how == 2 then given[o] = match end\n"
  "    return o\n"
  "  end\n"
  "  local function which(o, seeding)\n"
  "    local how, frame, match = now()\n"
  "    if how == 1 then\n"
  "      local d = drawn[o]\n"
  "      if seeding and not d then d = make(RNG) drawn[o] = d end\n"
  "      if d then return d end\n"
  "      local line, step = where(), match * 0x100000000 + frame\n"
  "      if not between[line] then between[line] = make(RNG) end\n"
  "      if passed[line] ~= step then begin(how, frame, match) seed(between[line], 1 + floor(draw() * 4294967295.0), 35) passed[line] = step end\n"
  "      return between[line]\n"
  "    end\n"
  "    if how == 2 then\n"
  "      if seeding then given[o] = match\n"
  "      elseif given[o] ~= match then\n"
  "        local line, step = where(), match * 0x100000000 + frame\n"
  "        if not fresh[line] then fresh[line] = make(RNG) end\n"
  "        if begun[line] ~= step then begin(how, frame, match) seed(fresh[line], 1 + floor(draw() * 4294967295.0), 35) begun[line] = step end\n"
  "        return fresh[line]\n"
  "      end\n"
  "    end\n"
  "    return o\n"
  "  end\n"
  "  for k, own in pairs(R) do\n"
  "    if type(k) == 'string' and k:sub(1, 2) ~= '__' and type(own) == 'function' then\n"
  "      R[k] = as_c(function(o, ...) if o ~= nil and ours[o] then o = which(o, k == 'SetSeed') end return own(o, ...) end)\n"
  "    end\n"
  "  end\n"
  "end\n"
  /* time: thirty steps are a second, and the game counts sixty pictures in it */
  "local EPOCH = 1767268800\n"
  "local os = os\n"
  "if os then\n"
  "  local time, clock, date = os.time, os.clock, os.date\n"
  "  if time then os.time = function(...) local how, frame = now() if how == 0 or (...) ~= nil then return time(...) end return EPOCH + frame // 30 end end\n"
  "  if clock then os.clock = function() local how, frame = now() if how == 0 then return clock() end return frame / 30 end end\n"
  "  if date then os.date = function(form, t)\n"
  "    local how, frame = now()\n"
  "    if how == 0 or t ~= nil then return date(form, t) end\n"
  "    form = form or '%c'\n"
  "    if type(form) == 'string' and form:sub(1, 1) ~= '!' then form = '!' .. form end\n"
  "    return date(form, EPOCH + frame // 30)\n"
  "  end end\n"
  "end\n"
  "local I = type(Isaac) == 'table' and Isaac or {}\n"
  "local ms, frames = I.GetTime, I.GetFrameCount\n"
  "if ms then I.GetTime = function() local how, frame = now() if how == 0 then return ms() end return frame * 1000 // 30 end end\n"
  "if frames then I.GetFrameCount = function() local how, frame = now() if how == 0 then return frames() end return how == 1 and 2 * frame + 1 or 2 * frame end end\n"
  /* the screen, which some mods measure to put things in the room: in a step, one of 480 by 270 that looks at the room or, in a room that does not fit, at the players */
  "local to_world, to_screen = I.ScreenToWorld, I.WorldToScreen\n"
  "local function eye()\n"
  "  local room, n, x, y = Game():GetRoom(), Game():GetNumPlayers(), 0.0, 0.0\n"
  "  local lo, hi, mid = room:GetTopLeftPos(), room:GetBottomRightPos(), room:GetCenterPos()\n"
  "  for i = 0, n - 1 do local p = I.GetPlayer(i).Position x, y = x + p.X / n, y + p.Y / n end\n"
  "  local function fit(at, lo, hi, mid, half) if hi - lo <= 2 * half then return mid end return math.max(lo + half, math.min(hi - half, at)) end\n"
  "  return fit(x, lo.X, hi.X, mid.X, 240 / 0.65), fit(y, lo.Y, hi.Y, mid.Y, 135 / 0.65)\n"
  "end\n"
  "if to_world and to_screen and Game and Vector then\n"
  "  I.ScreenToWorld = function(v) if now() ~= 2 or not v then return to_world(v) end local x, y = eye() return Vector((v.X - 240) / 0.65 + x, (v.Y - 135) / 0.65 + y) end\n"
  "  I.WorldToScreen = function(v) if now() ~= 2 or not v then return to_screen(v) end local x, y = eye() return Vector((v.X - x) * 0.65 + 240, (v.Y - y) * 0.65 + 135) end\n"
  "end\n"
  "for what, one in pairs({ GetScreenWidth = 480, GetScreenHeight = 270, GetScreenPointScale = 1 }) do\n"
  "  local own = I[what]\n"
  "  if own then I[what] = function() if now() ~= 2 then return own() end return one end end\n"
  "end\n"
  /* what the mods keep */
  "local kept, whose, room = {}, nil, now() == 3\n"                /* read for a room, they never see the player's own, until they are read again */
  "local function here() local how, _, match = now() if room then return kept end if how == 0 then return nil end if match ~= whose then kept, whose = {}, match end return kept end\n"
  "local function name(m) return type(m) == 'table' and rawget(m, 'Name') or m end\n"
  "local save, load, has, remove = I.SaveModData, I.LoadModData, I.HasModData, I.RemoveModData\n"
  "if save and load and has and remove then\n"
  "  I.SaveModData = function(m, d) local k = here() if not k or name(m) == nil then return save(m, d) end k[name(m)] = tostring(d) end\n"
  "  I.LoadModData = function(m) local k = here() if not k or name(m) == nil then return load(m) end return k[name(m)] or '' end\n"
  "  I.HasModData = function(m) local k = here() if not k or name(m) == nil then return has(m) end return k[name(m)] ~= nil end\n"
  "  I.RemoveModData = function(m) local k = here() if not k or name(m) == nil then return remove(m) end k[name(m)] = nil end\n"
  "end\n"
  /* settings that change what happens, not only what is seen */
  "local O, set = Options, { JacobEsauControls = 0, AnnouncerVoiceMode = 0, MouseControl = false }\n"
  "if O then Options = setmetatable({}, { __index = function(_, k) local v = set[k] if v ~= nil and now() ~= 0 then return v end return O[k] end, __newindex = function(_, k, v) O[k] = v end }) end\n"
  /* loose keys and the mouse */
  "local In = type(Input) == 'table' and Input or {}\n"
  "for what, none in pairs({ IsButtonPressed = false, IsButtonTriggered = false, IsMouseBtnPressed = false, GetButtonValue = 0.0 }) do\n"
  "  local own = In[what]\n"
  "  if own then In[what] = function(...) if now() == 0 then return own(...) end return none end end\n"
  "end\n"
  /* Whose pad: the game gives its number as it has it here, which is another in each device, and takes one from it before looking, so what it
     finds is not the pad they all share but the next, or the keyboard. Here it is the player's place, the same for all, and never 0. */
  "local C = type(EntityPlayer) == 'table' and (getmetatable(EntityPlayer) or {}).__class\n"
  "local get = type(C) == 'table' and rawget(C, '__propget')\n"
  "local id, player = get and get.ControllerIndex, I.GetPlayer\n"
  "if id and player and Game then\n"
  "  local function place(p)\n"
  "    local own = id(p)\n"
  "    if now() % 3 == 0 then return own end\n"
  "    for i = 0, Game():GetNumPlayers() - 1 do if id(player(i)) == own then return i + 1 end end\n"
  "    return own\n"
  "  end\n"
  "  place = as_c(place)\n"                                       /* of a property the game takes nothing but C, and closes */
  "  get.ControllerIndex = place\n"
  "  local K = rawget(C, '__const') K = type(K) == 'table' and rawget(K, '__propget')\n"
  "  if K and K.ControllerIndex then K.ControllerIndex = place end\n"
  "  for what, none in pairs({ IsActionPressed = false, IsActionTriggered = false, GetActionValue = 0.0 }) do\n"
  "    local own = In[what]\n"
  "    if own then In[what] = function(action, which, ...)\n"
  "      if now() % 3 == 0 then return own(action, which, ...) end\n"
  "      which = whole(which) if which == 0 then which = 1 end\n"
  "      if not which or which < 1 or which > Game():GetNumPlayers() then return none end\n"
  "      return own(action, id(player(which - 1)) + 1)\n"
  "    end end\n"
  "  end\n"
  "end\n"
  "local mouse = In.GetMousePosition\n"
  "if mouse then In.GetMousePosition = function(...) if now() == 0 or not Vector then return mouse(...) end return Vector(0, 0) end end\n";

static int duo_same_c(lua_State *L) {
  long long frame = 0, match = 0; int how = duo_same_now(&frame, &match);
  lua_pushinteger(L, how); lua_pushinteger(L, (lua_Integer)frame); lua_pushinteger(L, (lua_Integer)match); return 3;
}
/* who is asking: a number for the line of the mod, the same in every device wherever the mods are there, and the folder of the mod */
static int duo_same_where(lua_State *L) {
  lua_Debug d; unsigned long long h = 0xcbf29ce484222325ull; const char *s = "", *mod = ""; size_t n = 0; int line = 0;
  for (int i = 1; i < 16 && lua_getstack(L, i, &d); ++i) {
    if (!lua_getinfo(L, "Sl", &d) || !strcmp(d.what, "C") || !strcmp(d.source, "=tboidroid-same")) continue;
    s = d.source; line = d.currentline; break;
  }
  for (const char *p = s; p - s < 1024 && *p; ++p) if (!strncmp(p, "mods", 4) && (p[4] == '/' || p[4] == '\\')) { mod = p + 5; for (n = 0; mod[n] && mod[n] != '/' && mod[n] != '\\'; ++n) ; s = mod + n; break; }
  for (int i = 0; i < 256 && s[i]; ++i) h = (h ^ (unsigned char)(s[i] == '\\' ? '/' : s[i])) * 0x100000001b3ull;
  h = (h ^ (unsigned)line) * 0x100000001b3ull; lua_pushinteger(L, (lua_Integer)h); lua_pushlstring(L, mod, n); return 2;
}
/* a function of Lua's that is C's for who asks */
static int duo_same_call(lua_State *L) { lua_pushvalue(L, lua_upvalueindex(1)); lua_insert(L, 1); lua_call(L, lua_gettop(L) - 1, LUA_MULTRET); return lua_gettop(L); }
static int duo_same_as_c(lua_State *L) { lua_settop(L, 1); lua_pushcclosure(L, duo_same_call, 1); return 1; }
/* 1: it is in. 0: it was already, or it could not be. */
static int duo_same_in(lua_State *L) {
  static const char mark = 0; int was, top = lua_gettop(L);
  if (!lua_checkstack(L, 8)) return 0;
  was = lua_rawgetp(L, LUA_REGISTRYINDEX, &mark) != LUA_TNIL; lua_settop(L, top); if (was) return 0;
  lua_pushboolean(L, 1); lua_rawsetp(L, LUA_REGISTRYINDEX, &mark);
  if (luaL_loadbufferx(L, DUO_SAME, sizeof DUO_SAME - 1, "=tboidroid-same", "t") == LUA_OK) {
    lua_pushcfunction(L, duo_same_c); lua_pushcfunction(L, duo_same_as_c); lua_pushcfunction(L, duo_same_where);
    if (lua_pcall(L, 3, 0, 0) == LUA_OK) { lua_settop(L, top); return 1; }
  }
  fprintf(stderr, "[mods] the same game for all: %s\n", lua_tostring(L, -1)); lua_settop(L, top); return 0;
}
#endif
