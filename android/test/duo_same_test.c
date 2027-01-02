/* SPDX-License-Identifier: GPL-3.0-only
 * duo_same.h, in the game's own Lua: two devices with other clocks, other luck and other things kept go through the same game. */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
#include "../duo_same.h"
static int bad, n;
static void ok(const char *what, int is) { ++n; if (!is) { ++bad; printf("BAD  %s\n", what); } }
/* what the port says of the game */
static int g_in, g_step, g_load; static long long g_frame, g_match = 1;
int duo_same_now(long long *frame, long long *match) { *frame = g_frame; *match = g_match; return g_load ? 3 : !g_in ? 0 : g_step ? 2 : 1; }
static const char HOST[] =
  "real = { time = 0, kept = {}, keys = 0 }\n"
  "Isaac = { GetTime = function() return 5000 + SELF * 777 + real.time end, GetFrameCount = function() return SELF * 31 end,\n"
  "  SaveModData = function(m, d) real.kept[m.Name] = d end, LoadModData = function(m) return real.kept[m.Name] or '' end,\n"
  "  HasModData = function(m) return real.kept[m.Name] ~= nil end, RemoveModData = function(m) real.kept[m.Name] = nil end }\n"
  "Vector = setmetatable({ FromAngle = function(a) return Vector(math.cos(math.rad(a)), math.sin(math.rad(a))) end }, { __call = function(_, x, y) return { X = x, Y = y } end })\n"
  "own_options = { JacobEsauControls = SELF - 1, AnnouncerVoiceMode = SELF, MouseControl = SELF == 1, Language = 'l' .. SELF }\nOptions = setmetatable({}, { __index = own_options, __newindex = own_options })\n"
  "Random = function() return SELF * 1000 end\nRandomVector = function() return Vector(SELF, 0) end\n"
  /* the players: who sits at a keyboard has the shared pads 0 and 1; who has a pad of their own has it as 0 and the shared ones as 1 and 2 */
  "local pads = SELF == 1 and { [-2] = 'mine', [0] = 'one', 'two' } or { [-2] = 'mine', [0] = 'mine', 'one', 'two' }\n"
  "players = SELF == 1 and { { id = 0 }, { id = 1 } } or { { id = 1 }, { id = 2 } }\n"
  "local class = { __propget = { ControllerIndex = function(p) return p.id end } }\n"
  "given = class.__propget.ControllerIndex\nEntityPlayer = setmetatable({}, { __class = class })\n"
  "for _, p in ipairs(players) do setmetatable(p, { __index = function(q, k) local g = class.__propget[k] if g and g ~= given and debug.getinfo(g).what ~= 'C' then error('the game closes here') end return g and g(q) end }) end\n"
  "Isaac.GetPlayer = function(i) return players[(i or 0) + 1] or players[1] end\nGame = function() return { GetNumPlayers = function() return #players end, GetRoom = function() return room end } end\n"
  /* each device its own screen: 480x270 one and 584x270 the other, with its camera where it was left */
  "room = { w = 520, GetCenterPos = function(r) return Vector(60 + r.w / 2, 280) end, GetTopLeftPos = function() return Vector(60, 140) end, GetBottomRightPos = function(r) return Vector(60 + r.w, 420) end }\n"
  "Isaac.GetScreenWidth = function() return 376 + 104 * SELF end\nIsaac.GetScreenHeight = function() return 269 + SELF end\nIsaac.GetScreenPointScale = function() return SELF end\n"
  "Isaac.WorldToScreen = function(v) return Vector(v.X * .65 + SELF, v.Y * .65) end\nIsaac.ScreenToWorld = function(v) return Vector(v.X / .65 - SELF, v.Y / .65) end\n"
  /* as the game does: 0 is the keyboard, and one is taken from the rest */
  "local function pad(_, i) return pads[i == 0 and -2 or i < 0 and i or i - 1] end\n"
  "Input = { IsButtonPressed = function() return SELF == 1 end, IsButtonTriggered = function() return SELF == 1 end, GetButtonValue = function() return SELF end,\n"
  "  IsMouseBtnPressed = function() return SELF == 1 end, GetMousePosition = function() return Vector(SELF, SELF) end, IsActionPressed = pad, IsActionTriggered = pad, GetActionValue = pad }\n"
  /* the generators a mod makes: of what the class has, the game takes nothing but C's, and closes */
  "local make = {}\nmake.__index = function(_, k) local f = rawget(make, k) if f and not born[f] and debug.getinfo(f).what ~= 'C' then error('the game closes here') end return f end\n"
  "function make.SetSeed(o, seed, shift) assert(seed ~= 0 and shift) o.s = seed end\nfunction make.GetSeed(o) return o.s end\n"
  "function make.Next(o) o.s = (o.s * 1103515245 + 12345) & 0xffffffff return o.s end\n"
  "function make.RandomInt(o, n) return (make.Next(o) >> 8) % n end\nfunction make.RandomFloat(o) return (make.Next(o) >> 8) / 16777216.0 end\n"
  "born = {} for _, f in pairs(make) do born[f] = true end\n"
  "RNG = setmetatable({}, { __class = make, __call = function() return setmetatable({ s = 7 }, make) end })\n"
  "math.randomseed(SELF * 99)\n";
static lua_State *device(int self) {
  lua_State *L = luaL_newstate(); luaL_openlibs(L); lua_pushinteger(L, self); lua_setglobal(L, "SELF");
  if (luaL_dostring(L, HOST)) { printf("BAD host %s\n", lua_tostring(L, -1)); exit(1); }
  return L;
}
static char out[2][65536];
static const char *run(lua_State *L, const char *src) {
  int t = lua_gettop(L); static char r[2][65536]; static int k; k ^= 1;
  if (luaL_dostring(L, src)) snprintf(r[k], sizeof r[k], "ERROR %s", lua_tostring(L, -1)); else snprintf(r[k], sizeof r[k], "%s", luaL_tolstring(L, -1, NULL));
  lua_settop(L, t); return r[k];
}
static int same(lua_State *a, lua_State *b, const char *src) { snprintf(out[0], sizeof *out, "%s", run(a, src)); snprintf(out[1], sizeof *out, "%s", run(b, src)); return !strcmp(out[0], out[1]) && strncmp(out[0], "ERROR", 5); }
#define TEN "local t = {} for i = 1, 10 do t[i] = math.random(1000000) .. '/' .. math.random() .. '/' .. math.random(-5, 5) end return table.concat(t, ' ')"
int main(void) {
  lua_State *a = device(1), *b = device(2); char was[4096], x[4096];
  ok("without it they go apart", !same(a, b, TEN));
  ok("it goes in", duo_same_in(a) && duo_same_in(b)); ok("once", !duo_same_in(a));
  /* alone, or in a room without mods: nothing of the game's own changes */
  ok("alone, each its own luck", !same(a, b, TEN)); ok("alone, its own clock", !same(a, b, "return Isaac.GetTime()"));
  ok("alone, its own keys", !strcmp(run(a, "return Input.IsButtonPressed(1, 0)"), "true")); ok("alone, it is kept", !strcmp(run(a, "local m = {Name='m'} Isaac.SaveModData(m, 'mine') return real.kept.m"), "mine"));
  run(b, "real.kept.m = 'other'");
  /* playing together */
  g_in = 1; g_step = 1; g_frame = 100;
  ok("the same luck", same(a, b, TEN)); snprintf(was, sizeof was, "%s", out[0]);
  ok("and it goes on", same(a, b, TEN) && strcmp(was, out[0]));
  g_frame = 101; ok("the same in the next", same(a, b, TEN)); ok("which is another", strcmp(was, out[0]));
  g_frame = 100; ++g_match; same(a, b, TEN); ok("another game, other luck", strcmp(was, out[0])); --g_match;
  /* one of them asks more often while drawing, or has been apart: from the next step they are together again */
  g_frame = 200; run(a, "for i = 1, 7 do math.random() end return 0"); g_frame = 201; ok("apart for a step only", same(a, b, TEN));
  g_step = 0; run(a, "for i = 1, 3 do math.random() end return 0"); g_step = 1; ok("drawing takes nothing from the game's luck", same(a, b, TEN));
  /* between two steps the game also moves the players, on its way to drawing, and tells the mods: what they ask for there is the same too */
  g_frame = 202; g_step = 0; ok("between steps, the same luck", same(a, b, TEN)); snprintf(was, sizeof was, "%s", out[0]); g_step = 1; ok("which is not the step's", same(a, b, TEN) && strcmp(was, out[0]));
  g_step = 0; run(a, "math.randomseed(5) return math.random()"); g_step = 1; ok("a seed between steps stays there", same(a, b, TEN));
  g_step = 0; run(a, "for i = 1, 3 do math.random() end return 0"); g_frame = 203; ok("between other two, together again", same(a, b, TEN)); g_step = 1;
  /* as Lua's own: what it takes and what it gives */
  g_frame = 300; ok("whole numbers, inside", !strcmp(run(a, "local lo, hi = 9, 0 for i = 1, 5000 do local r = math.random(6) if math.type(r) ~= 'integer' or r < 1 or r > 6 then return 'out' end lo = math.min(lo, r) hi = math.max(hi, r) end return lo .. hi"), "16"));
  ok("with both ends", !strcmp(run(a, "local s = {} for i = 1, 5000 do s[math.random(-2, 2)] = true end local c = 0 for k in pairs(s) do c = c + 1 end return c"), "5"));
  ok("a fraction", !strcmp(run(a, "local m = 0 for i = 1, 5000 do local r = math.random() if r < 0 or r >= 1 then return 'out' end m = m + r end return m / 5000 > .47 and m / 5000 < .53"), "true"));
  ok("3.0 is 3", !strcmp(run(a, "return math.type(math.random(3.0))"), "integer")); ok("one side", !strcmp(run(a, "return math.random(4, 4)"), "4"));
  g_frame = 301; ok("the biggest", same(a, b, "return math.random(0, math.maxinteger) .. ' ' .. math.random(1, math.maxinteger)") && !strstr(out[0], "-"));
  snprintf(x, sizeof x, "%s", run(a, "return select(2, pcall(math.random, 5, 1))")); ok("the same complaint: empty", strstr(x, "interval is empty") != NULL);
  snprintf(x, sizeof x, "%s", run(a, "return select(2, pcall(math.random, 1.5))")); ok("the same complaint: 1.5", strstr(x, "integer representation") != NULL);
  snprintf(x, sizeof x, "%s", run(a, "return select(2, pcall(math.random, 1, 2, 3))")); ok("the same complaint: three", strstr(x, "wrong number") != NULL);
  snprintf(x, sizeof x, "%s", run(a, "return select(2, pcall(math.random, nil))")); ok("the same complaint: nil", strstr(x, "number expected") != NULL);
  /* a mod that sets the seed itself */
  ok("a seed", same(a, b, "math.randomseed(42) local x = math.random(1e6 // 1 | 0) math.randomseed(42) return x == math.random(1000000) and x")); ok("a seed that is right", strcmp(out[0], "false"));
  ok("a seed from the clock", same(a, b, "math.randomseed(os.time()) return math.random(1000000)")); ok("a seed with a fraction", same(a, b, "math.randomseed(1.5) return math.random(1000000)"));
  /* clocks */
  ok("the same clock", same(a, b, "return Isaac.GetTime() .. ' ' .. os.time() .. ' ' .. os.clock() .. ' ' .. os.date() .. ' ' .. os.date('*t').hour .. ' ' .. Isaac.GetFrameCount()"));
  g_frame = 300; long long t0 = atoll(run(a, "return Isaac.GetTime()")); long long o0 = atoll(run(a, "return os.time()")), c0 = atoll(run(a, "return os.clock() * 1000 // 1 | 0")), n0 = atoll(run(a, "return Isaac.GetFrameCount()"));
  g_frame = 330; ok("a second is a second", llabs(atoll(run(a, "return Isaac.GetTime()")) - t0 - 1000) <= 1);
  ok("a whole number, as the game's", !strcmp(run(a, "return math.type(Isaac.GetTime()) .. math.type(os.time()) .. math.type(os.clock())"), "integerintegerfloat"));
  ok("thirty steps are a second, in all its clocks", atoll(run(a, "return os.time()")) - o0 == 1 && llabs(atoll(run(a, "return os.clock() * 1000 // 1 | 0")) - c0 - 1000) <= 1);
  ok("and sixty of the pictures it counts, one for the step and one for what is drawn after", atoll(run(a, "return Isaac.GetFrameCount()")) - n0 == 60); g_step = 0; ok("the one drawn is the next", atoll(run(a, "return Isaac.GetFrameCount()")) - n0 == 61); g_step = 1;
  g_step = 0; ok("drawing goes by the same clock", llabs(atoll(run(a, "return Isaac.GetTime()")) - t0 - 1000) <= 1); g_step = 1;
  ok("a date that is given is that date", !strcmp(run(a, "return os.date('!%Y', 0)"), "1970") && !strcmp(run(a, "return os.time({year=2000,month=1,day=2,hour=12}) == os.time({year=2000,month=1,day=2,hour=12})"), "true"));
  /* what the mods keep: everyone begins without it, it works while it lasts, and nobody's own is touched */
  ok("nothing kept to begin with", same(a, b, "local m = {Name='m'} return tostring(Isaac.HasModData(m)) .. Isaac.LoadModData(m)") && !strcmp(out[0], "false"));
  ok("it keeps", same(a, b, "local m = {Name='m'} Isaac.SaveModData(m, 'new') return tostring(Isaac.HasModData(m)) .. Isaac.LoadModData({Name='m'})") && !strcmp(out[0], "truenew"));
  ok("each mod its own", !strcmp(run(a, "return Isaac.LoadModData({Name='z'})"), "")); ok("their own is as it was", !strcmp(run(a, "return real.kept.m"), "mine") && !strcmp(run(b, "return real.kept.m"), "other"));
  ok("it goes away", !strcmp(run(a, "local m = {Name='m'} Isaac.RemoveModData(m) return tostring(Isaac.HasModData(m)) .. real.kept.m"), "falsemine"));
  run(a, "Isaac.SaveModData({Name='m'}, 'old game') return 0"); ++g_match; ok("another game begins without it too", !strcmp(run(a, "return Isaac.LoadModData({Name='m'})"), ""));
  /* keys and mouse, which the game does not share; what it does share is left */
  ok("no loose keys", same(a, b, "local p = Input.GetMousePosition() return tostring(Input.IsButtonPressed(1, 0)) .. tostring(Input.IsButtonTriggered(1, 0)) .. Input.GetButtonValue(1, 0) .. tostring(Input.IsMouseBtnPressed(0)) .. p.X .. p.Y") && !strcmp(out[0], "falsefalse0.0false00"));
#define PADS "local t = {} for i = 0, 1 do local c = Isaac.GetPlayer(i).ControllerIndex t[#t + 1] = c .. Input.IsActionPressed(1, c) .. Input.IsActionTriggered(1, c) .. Input.GetActionValue(1, c) end return table.concat(t, ' ')"
  ok("each player's buttons, from the pad they all share", same(a, b, PADS) && !strcmp(out[0], "1oneoneone 2twotwotwo"));
  g_step = 0; ok("and while drawing", same(a, b, PADS) && !strcmp(out[0], "1oneoneone 2twotwotwo")); g_step = 1;
  ok("the keyboard is the first player", same(a, b, "return Input.IsActionPressed(1, 0)") && !strcmp(out[0], "one"));
  ok("nobody there, nothing pressed", same(a, b, "return tostring(Input.IsActionPressed(1, 7)) .. tostring(Input.IsActionTriggered(1, -1)) .. Input.GetActionValue(1, 3)") && !strcmp(out[0], "falsefalse0.0"));
  run(a, "table.insert(players, 2, setmetatable({ id = 0 }, getmetatable(players[1]))) return 0"); run(b, "table.insert(players, 2, setmetatable({ id = 1 }, getmetatable(players[1]))) return 0");
  ok("two who go together have the same pad", same(a, b, "return Isaac.GetPlayer(0).ControllerIndex .. Isaac.GetPlayer(1).ControllerIndex .. Isaac.GetPlayer(2).ControllerIndex .. Input.IsActionPressed(1, Isaac.GetPlayer(2).ControllerIndex)") && !strcmp(out[0], "113two"));
  /* settings that change what happens; those that only change what is seen are each one's */
#define OPT "return tostring(Options.JacobEsauControls) .. tostring(Options.AnnouncerVoiceMode) .. tostring(Options.MouseControl)"
  ok("the same settings", same(a, b, OPT) && !strcmp(out[0], "00false")); ok("the language, its own", !strcmp(run(b, "return Options.Language"), "l2"));
  g_step = 0; ok("between steps, the same settings", same(a, b, OPT) && !strcmp(out[0], "00false")); g_step = 1; ok("a setting can be changed", !strcmp(run(b, "Options.Language = 'x' return own_options.Language"), "x"));
  /* the screen: in a step, one for all, looking at the room or, if it does not fit, at the players; drawing, each its own */
#define SCREEN "local p, q = Isaac.ScreenToWorld(Vector(0, 0)), Isaac.WorldToScreen(Vector(320, 280)) return Isaac.GetScreenWidth() .. ' ' .. Isaac.GetScreenHeight() .. ' ' .. Isaac.GetScreenPointScale() .. ' ' .. math.floor(p.X * 10 + .5) .. ' ' .. math.floor(p.Y * 10 + .5) .. ' ' .. math.floor(q.X * 10 + .5) .. ' ' .. math.floor(q.Y * 10 + .5)"
  run(a, "for i, p in ipairs(players) do rawset(p, 'Position', Vector(1000 + i, 280)) end return 0"); run(b, "for i, p in ipairs(players) do rawset(p, 'Position', Vector(1000 + i, 280)) end return 0");
  ok("the same screen", same(a, b, SCREEN)); ok("the room in the middle", !strcmp(out[0], "480 270 1 -492 723 2400 1350"));
  g_step = 0; ok("drawing, each its own", !same(a, b, SCREEN) && !strncmp(out[0], "480 270 1", 9) && !strncmp(out[1], "584 271 2", 9)); g_step = 1;
  run(a, "room.w = 1040 return 0"); run(b, "room.w = 1040 return 0"); ok("a wide room, the same", same(a, b, SCREEN)); ok("to its edge at most", !strcmp(run(a, "local q = Isaac.ScreenToWorld(Vector(480, 0)) return math.floor(q.X + .5)"), "1100"));
  ok("back and forth", !strcmp(run(a, "local v = Isaac.ScreenToWorld(Isaac.WorldToScreen(Vector(123, 45))) return math.floor(v.X + .5) .. ' ' .. math.floor(v.Y + .5)"), "123 45"));
  g_in = 0; ok("alone, its own", !strncmp(run(b, SCREEN), "584 271 2", 9)); g_in = 1;
  /* the game's own luck */
#define ITS "local t = {} for i = 1, 5 do local v = RandomVector() t[i] = Random() .. '/' .. v.X .. '/' .. v.Y end return table.concat(t, ' ')"
  g_frame = 700; ok("the game's own luck, the same", same(a, b, ITS)); snprintf(was, sizeof was, "%s", out[0]); ok("and it goes on", same(a, b, ITS) && strcmp(was, out[0]));
  ok("a whole number it can take", !strcmp(run(a, "for i = 1, 5000 do local r = Random() if math.type(r) ~= 'integer' or r < 1 or r > 0xFFFFFFFF then return r end end return 'yes'"), "yes"));
  ok("of length one, every way", !strcmp(run(a, "local x, y = 0, 0 for i = 1, 5000 do local v = RandomVector() if math.abs(v.X * v.X + v.Y * v.Y - 1) > 1e-9 then return 'long' end x, y = x + v.X, y + v.Y end return math.abs(x) < 300 and math.abs(y) < 300 and 'yes' or x .. ' ' .. y"), "yes"));
  g_frame = 701; g_step = 0; ok("between steps, the game's luck too", same(a, b, ITS)); g_step = 1;
  /* the generators the mods make: when they load, with a seed of their own, and use while drawing too */
#define ROLL "local t = {} for i = 1, 4 do t[i] = old:RandomInt(1000) .. '/' .. old:RandomFloat() .. '/' .. old:Next() .. '/' .. old:GetSeed() end return table.concat(t, ' ')"
  g_in = 0; run(a, "old = RNG() old:SetSeed(Random() + 1, 35) return 0"); run(b, "old = RNG() old:SetSeed(Random() + 1, 35) old:Next() return 0");
  ok("alone, a mod's generator is as the game made it", !strcmp(run(a, "local r = RNG() r:SetSeed(5, 35) return r:Next() .. ' ' .. r:GetSeed()"), "1222621274 1222621274") && !same(a, b, ROLL));
  g_in = 1; g_frame = 800; ok("a generator from before, the same", same(a, b, ROLL)); snprintf(was, sizeof was, "%s", out[0]); ok("and it goes on", same(a, b, ROLL) && strcmp(was, out[0]));
  g_step = 0; run(a, "for i = 1, 9 do old:Next() end old:SetSeed(77, 35) return 0"); ok("a seed while drawing holds there", !strcmp(run(a, "old:SetSeed(5, 35) return old:Next()"), "1222621274"));
  g_step = 1; g_frame = 810; g_step = 0; ok("between steps, a generator from before gives the same", same(a, b, "fresh_ = RNG() return fresh_:Next() .. ' ' .. fresh_:RandomInt(1000)"));
  ok("and one with a seed given there", same(a, b, "fresh_:SetSeed(9, 35) return fresh_:Next()"));
  g_step = 1; g_frame = 801; ok("drawing does not spend it", same(a, b, ROLL)); g_frame = 802; ok("another step, another luck", same(a, b, ROLL) && strcmp(was, out[0]));
  ok("a seed that is the same is kept", same(a, b, "old:SetSeed(99, 35) return old:Next()")); g_frame = 803; snprintf(was, sizeof was, "%s", run(a, "local r = RNG() r:SetSeed(99, 35) r:Next() return r:Next()"));
  g_step = 0; run(b, "old:Next() return 0"); g_step = 1; ok("in later steps, and after drawing", same(a, b, "return old:Next()") && !strcmp(was, out[0]));
  ok("one made in a step", same(a, b, "new = RNG() return new:GetSeed() .. ' ' .. new:Next()") && !strncmp(out[0], "7 ", 2));
  g_frame = 804; run(a, "other = RNG() return 0"); g_in = 0; run(a, "other = RNG() return 0"); run(b, "other = RNG() return 0"); g_in = 1;
#define OTHER "return other:Next()"
  same(a, b, OTHER); run(b, OTHER); ++g_match; ok("another game in the same step, begun again", same(a, b, OTHER)); ok("and one with a seed", same(a, b, ROLL));
  ok("they are not kept for ever", !strcmp(run(a, "local w = setmetatable({}, { __mode = 'k' }) for i = 1, 100 do local r = RNG() r:Next() w[r] = 1 end collectgarbage() collectgarbage() return next(w) == nil"), "true"));
  /* one of them spends more in a place, for something only seen or heard there: the rest of the step is still the same */
  static const char ONE[] = "function spend() return math.random() + Random() + RandomVector().X end\nfunction loose() return (old2:Next()) end\nfunction seeds(x) math.randomseed(x) end";
  static const char TWO[] = "function take() return math.random(1000000) .. '/' .. Random() end\nfunction turn() return RandomVector().X end\nfunction roll() return old2:RandomInt(1000000) .. '/' .. old2:Next() end\nfunction more() return (math.random(1000000)) end";
#define IN(L, folder, file, code) (luaL_loadbuffer(L, code, strlen(code), folder file) || lua_pcall(L, 0, 0, 0))
  g_in = 0; run(a, "old2 = RNG() return 0"); run(b, "old2 = RNG() return 0"); g_in = 1;
  int put = IN(a, "@//mods/one_1/", "main.lua", ONE) | IN(b, "@C:\\game\\mods\\one\\", "main.lua", ONE) | IN(a, "@//mods/two_2/", "a/b.lua", TWO) | IN(b, "@C:\\game\\mods\\two\\", "a\\b.lua", TWO); ok("two mods", !put);
#define ALL "return take() .. ' ' .. turn() .. ' ' .. roll() .. ' ' .. more()"
  g_frame = 900; run(a, "spend() loose() return 0"); ok("what one spends of its own does not move the others", same(a, b, ALL)); snprintf(was, sizeof was, "%s", out[0]);
  ok("nor the places after it", same(a, b, "return more()")); g_frame = 901; ok("and it is another in the next step", same(a, b, ALL) && strcmp(was, out[0]));
  g_frame = 902; ok("each place its own", !strcmp(run(a, "return tostring(take():match('%d+') ~= tostring(more()))"), "true"));
  g_frame = 903; run(a, "more() return 0"); run(b, "return 0"); run(a, "seeds(5) return 0"); run(b, "seeds(5) return 0"); ok("a mod's seed is for that mod", !same(a, b, "return more()"));
  ok("a call that leaves no place behind", same(a, b, "local function f() return math.random(1000000) end return f() .. ' ' .. f()"));
  ok("and goes with it to any of its places", same(a, b, "return spend()")); snprintf(was, sizeof was, "%s", out[0]); g_frame = 950; run(a, "seeds(5) take() return 0"); ok("whatever the others spend, and whenever it is", !strcmp(run(a, "return spend()"), was));
  /* back alone */
  g_in = 0; ok("back, one's own things", !strcmp(run(a, "return Isaac.LoadModData({Name='m'}) .. tostring(Input.IsButtonPressed(1, 0))"), "minetrue")); ok("back, one's own pads", !strcmp(run(b, "return Isaac.GetPlayer(0).ControllerIndex .. Input.IsActionPressed(1, 1) .. Random()"), "1mine2000")); ok("back, one's own luck", !same(a, b, TEN));
  /* a game without some of these */
  lua_State *c = luaL_newstate(); luaL_openlibs(c); luaL_dostring(c, "os = nil Isaac = {} Input = nil"); ok("less to go by", duo_same_in(c)); g_in = 1; ok("and the luck is still the same", atoi(run(c, "return math.random(10)")) > 0);
  /* The mods are read again for each game of the room: what one of them picks while it is being read is the same for all, and what they keep is
     never the player's own, not even when the others have gone and one goes on alone with those same mods. */
  { lua_State *p = device(1), *q = device(2); run(p, "real.kept.m = 'mine'"); run(q, "real.kept.m = 'other'"); g_in = 0; g_load = 1; g_match = 9; g_frame = 0;
    ok("it goes in while they are read", duo_same_in(p) && duo_same_in(q));
#define READ "m = { Name = 'm' } first = math.random(0, 6) .. ' ' .. math.random() .. ' ' .. Random() r = RNG() r:SetSeed(Random(), 35) had = tostring(Isaac.HasModData(m)) .. Isaac.LoadModData(m) at = Isaac.GetTime() .. ' ' .. os.time() return first .. ' ' .. r:Next() .. ' ' .. had .. ' ' .. at"
    ok("read the same in all", same(p, q, READ)); ok("with nothing of the player's", !strcmp(run(p, "return had"), "false")); snprintf(was, sizeof was, "%s", run(p, "return first"));
    ok("in a room, no pads yet", !strcmp(run(p, "local q = Isaac.GetPlayer(0) return q.ControllerIndex"), "0"));
    g_load = 0; run(p, "Isaac.SaveModData(m, 'default') return 0"); ok("in the room, before the game, nothing of the player's is written", !strcmp(run(p, "return real.kept.m .. Isaac.LoadModData(m)"), "minedefault"));
    g_in = 1; g_step = 1; g_frame = 5; ok("and the game goes on the same", same(p, q, "Isaac.SaveModData(m, 'room') return math.random() .. r:Next() .. Isaac.LoadModData(m)"));
    g_in = 0; run(p, "Isaac.SaveModData(m, 'after') Isaac.RemoveModData({ Name = 'n' }) return 0"); ok("nor when the others have gone", !strcmp(run(p, "return real.kept.m .. Isaac.LoadModData(m)"), "mineafter"));
    ok("alone again, its own luck", !same(p, q, TEN)); lua_close(p); lua_close(q);
    p = device(1); g_load = 1; g_match = 10; duo_same_in(p); run(p, READ); g_load = 0; ok("another game, other luck while read", strcmp(was, run(p, "return first"))); lua_close(p); g_match = 1; }
  printf("%s  the same game with mods: %d checks\n", bad ? "BAD" : "good", n); return bad != 0;
}
