/* TboiDroid Duo, Copyright (C) 2026 espi0207 <https://github.com/espi0207/tboidroid-duo>
 * SPDX-License-Identifier: GPL-3.0-only */
/* TboiDroid Link: playing together with mods (mods=1 in tboidroid-link.ini; without it nothing here is done).
 *
 * The game does not go online with mods on, and it is right: with strangers, and with Steam's tables, everyone has to have the
 * same game. That stays. Here the only rooms there are, are duo_net.c's, for friends who have the same mods, and only when that
 * is certain (link_mods is told which objects answer for the rooms) is the game's "no, there are mods" taken as a yes. Its other
 * reasons for saying no are left as they are, and no score is sent to Steam's tables while there are mods. */
#include <windows.h>
#include <wchar.h>
#include <stdio.h>
#include <string.h>
#include "isaac_host.h"
#include "../android/duo_draw.h"
#include "../android/duo_net.h"
#include "../android/duo_pick.h"
#include "../android/duo_again.h"
void duo_mods_start(int on); int duo_mods_ready(void), duo_mods_wanted(void); int duo_mods_any(void); unsigned long long duo_net_match(void);

/* The places, by version of the game: from versions/1.9.7.22.json and the game's own list of what it uses. */
typedef struct { uint32_t may, step, step_to, draw, draw_to, manager, first, last, frame, file, buffer, items, items_to, who, gone, again, menu, console, lua, fail, fail_to, data, data_is, run, effects; } places;
static const places P20 = {0x9215e0, 0x94696c, 0x9c2e40, 0x946971, 0x96b300, 0xc9b194, 0x4b6a8, 0x4b6ac, 0x4b6b4, 0xb3b3c4, 0xb3b3ac, 0x92e810, 0xb114cf, 0xb901e0, 0x75ce70, 0x904390, 0xc9b9a4, 0x2a990, 0xc9a614, 0x87aac1, 0x87aa3a, 0x88734a, 0x6bcd00, 0x970550, 0x9033f0};
static const places P22 = {0x927da0, 0x94d15c, 0x9caa00, 0x94d161, 0x9725a0, 0xca41dc, 0x4b6b0, 0x4b6b4, 0x4b6bc, 0xb433c4, 0xb433ac, 0x934ff0, 0xb195bf, 0xb97800, 0x762c80, 0x90aa50, 0xca49e8, 0x2a998, 0xca3650, 0x881451, 0x8813ca, 0x88dcda, 0x6c1920, 0x9777b0, 0x909ab0};
static const places *P; static uint32_t g_state; static int g_rooms_are_ours, g_shared;

#define THIS __attribute__((thiscall))
static int put(uint32_t at, const void *b, size_t n) {
  DWORD old; if (!VirtualProtect((void *)(uintptr_t)at, n, PAGE_EXECUTE_READWRITE, &old)) return 0;
  memcpy((void *)(uintptr_t)at, b, n); VirtualProtect((void *)(uintptr_t)at, n, old, &old); FlushInstructionCache(GetCurrentProcess(), (void *)(uintptr_t)at, n); return 1;
}
static void jump(uint8_t *c, uint8_t op, uint32_t from, const void *to) { int32_t d = (int32_t)((uint32_t)(uintptr_t)to - from - 5u); c[0] = op; memcpy(c + 1, &d, 4); }

/* ---- the same game for all: duo_same.h, in the game's Lua ---------- */
__attribute__((used)) int link_step; __attribute__((used)) uint32_t link_step_to, link_draw_to; extern char link_steps[], link_draws[];
__asm__(".text\n.globl _link_steps\n_link_steps:\n  pushl %ecx\n  call _link_before\n  popl %ecx\n  movl $1, _link_step\n  jmp *_link_step_to\n.globl _link_draws\n_link_draws:\n  movl $0, _link_step\n  call _link_again\n  testl %eax, %eax\n  jne 1f\n  jmp *_link_draw_to\n1: ret\n");
/* before a step: the mods are read again for a room with mods, and after it (duo_again.h) */
static duo_again g_again; static int g_reading;
static uint32_t manager(void) { return P ? isaac_r32(P->manager + link_moved) : 0; }
static int with_others(void) { uint32_t m = manager(); return m && isaac_r32(m + P->first) != isaac_r32(m + P->last); }
static duo_hush g_hush;
static void hush(int on) { uint32_t e = P ? isaac_r32(P->lua + link_moved) : 0; unsigned *heard = e ? (unsigned *)(uintptr_t)isaac_r32(e) : NULL; if (on) duo_hush_on(&g_hush, heard); else duo_hush_off(&g_hush, heard); }
__attribute__((used)) void __cdecl link_before(void) {
  hush(0);
  uint32_t m = manager(); if (!m || !duo_again_now(&g_again, duo_net_match(), with_others(), isaac_r32(P->menu + link_moved) != 0)) return;
  DWORD from = GetTickCount(); g_reading = 1; ((void (__attribute__((thiscall)) *)(uint32_t))(uintptr_t)(P->again + link_moved))(m + P->console); g_reading = 0;
  /* as the game goes on after it in its own menu, and in its order for the effects (jit_dispatch.c, h_step) */
  ((void (__attribute__((thiscall)) *)(uint32_t, uint32_t))(uintptr_t)(P->run + link_moved))(m, isaac_r32(m + 0x10)); ((void (__attribute__((thiscall)) *)(uint32_t))(uintptr_t)(P->effects + link_moved))(m + P->console);
  isaac_log("[mods] read again %s, in %u ms", g_again.of ? "for the room" : "after the room", (unsigned)(GetTickCount() - from));
}
int duo_same_now(long long *frame, long long *match) {
  static uint32_t last = ~0u; static long long is; uint32_t m = manager();
  if (g_reading) { *frame = 0; *match = (long long)g_again.of; return g_again.of ? 3 : 0; }
  if (!with_others()) { last = ~0u; return 0; }
  uint32_t f = isaac_r32(m + P->frame); if (f != last) { last = f; is = (long long)duo_net_match(); }
  *frame = f; *match = is; if (is) g_shared = 1;
  return !is ? 0 : link_step ? 2 : 1;
}
/* one drawing for each step (duo_draw.h): not 0, this time there is none */
__attribute__((used)) int __cdecl link_again(void) {
  static duo_draw d; long long f = 0, m = 0; int how = duo_same_now(&f, &m); static LARGE_INTEGER hz; LARGE_INTEGER t;
  if (!hz.QuadPart) QueryPerformanceFrequency(&hz);
  QueryPerformanceCounter(&t); hush(0); int now = duo_draw_now(&d, (double)t.QuadPart * 1000.0 / (double)hz.QuadPart, how, f); if (now) { if (now == 2) hush(1); return 0; }
  Sleep(1); return 1;
}
struct lua_State; void duo_same_before(struct lua_State *L, const char *chunk);
static int (__cdecl *s_file)(struct lua_State *, const char *, const char *), (__cdecl *s_buffer)(struct lua_State *, const char *, size_t, const char *, const char *);
static int __cdecl l_file(struct lua_State *L, const char *f, const char *m) { duo_same_before(L, f); return s_file(L, f, m); }
/* what the game keeps in Lua by number (duo_lua_refs.h), in same.c, that is the one that knows Lua */
int __cdecl link_ref(struct lua_State *, int); void __cdecl link_unref(struct lua_State *, int, int); int __cdecl link_rawgeti(struct lua_State *, int, long long); void __cdecl link_close(struct lua_State *); int link_ref_old(int);
typedef void *(THIS *data_fn)(uint32_t, void *); static data_fn s_data;
static void *THIS data(uint32_t e, void *to) { uint32_t d = isaac_r32(e + 0x408u); if (d && link_ref_old((int)isaac_r32(d + 4u))) isaac_w32(e + 0x408u, 0); return s_data(e, to); }
static int __cdecl l_buffer(struct lua_State *L, const char *b, size_t n, const char *c, const char *m) { duo_same_before(L, c); return s_buffer(L, b, n, c, m); }
/* Lua, before the game starts one: the order of pairs() (duo_lua_seed.h), and sines and their like (link.c). In lua_newstate, the
 * call whose answer is kept as the seed, known by what is around it. */
struct link_number { const char *name; void (*f)(void); };
int link_lua(const struct link_number *n, int many) {
  uint8_t *m = (uint8_t *)GetModuleHandleA("Lua5.3.3r.dll"); if (!m) return 0;
  uint8_t *f = (uint8_t *)GetProcAddress((HMODULE)m, "lua_newstate"); static const uint8_t A[] = {0x89, 0x7e, 0x7c, 0xe8}, B[] = {0x89, 0x46, 0x38, 0xba}, S[] = {0xb8, 0xde, 0xc0, 0xaa, 0x15}; int at = -1;
  for (int i = 0; f && i < 0x180; ++i) if (!memcmp(f + i, A, 4) && !memcmp(f + i + 8, B, 4)) { if (at >= 0) return 0; at = i + 3; }
  if (at < 0) return 0;
  const IMAGE_NT_HEADERS32 *h = (const IMAGE_NT_HEADERS32 *)(m + ((const IMAGE_DOS_HEADER *)m)->e_lfanew); int done = 0;
  for (const IMAGE_IMPORT_DESCRIPTOR *d = (const void *)(m + h->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress); d->Name; ++d) {
    const uint32_t *t = (const uint32_t *)(m + (d->OriginalFirstThunk ? d->OriginalFirstThunk : d->FirstThunk)); uint32_t *to = (uint32_t *)(m + d->FirstThunk);
    for (; *t; ++t, ++to) for (int i = 0; !(*t >> 31) && i < many; ++i) if (!strcmp((const char *)m + *t + 2, n[i].name)) { uint32_t v = (uint32_t)(uintptr_t)n[i].f; done += put((uint32_t)(uintptr_t)to, &v, 4); }
  }
  isaac_log("Lua: %d of %d numbers", done, many); return done == many && put((uint32_t)(uintptr_t)(f + at), S, 5);
}

/* Before each room, online, the game copies how many the player has of each item to a table with places for its own 733, and with a
 * mod's items goes over what comes after it, where its Manager is. Here, the ones that fit (jit_dispatch.c, h_items). */
static void *__cdecl items(void *to, const void *from, size_t n) { return memcpy(to, from, n > 0xb74u ? 0xb74u : n); }

/* Somebody goes, or the games come apart, and their character is destroyed while the mods still ask things of it: after playing with
 * others and mods, it is left as it is (jit_dispatch.c, h_gone). In the characters' table, the first. */
typedef uint32_t (THIS *gone_fn)(uint32_t, int); static gone_fn s_gone;
static uint32_t THIS gone(uint32_t me, int how) { return g_shared ? me : s_gone(me, how); }

/* ---- the mods' characters in the room (duo_pick.h) ------------------ */
/* As in jit_dispatch.c, the same places. `at`: a few whole instructions, LEN bytes, none of them relative; there the game jumps to a
 * piece of code of ours that asks one of these, with its registers: not 0, it goes on at `to` (0: returns to its caller); 0, as it was. */
typedef struct { uint32_t edi, esi, ebp, esp, ebx, edx, ecx, eax, flags; } regs;
typedef struct { uint32_t pairs, configs, keep, keep_to; struct { uint32_t at, to; } h[7]; } picks;
static const picks K20 = {0xc9f0dc, 0x2a948, 0x8f2ba7, 0x95f540, {{0x8f7fc2, 0x8f7fdd}, {0x8f7fdd, 0x8f7ffd}, {0x8f7f29, 0x8f8058}, {0x8f8316, 0}, {0x8f8080, 0}, {0x8f7963, 0}, {0x95f5c0, 0}}};
static const picks K22 = {0xca811c, 0x2a950, 0x8f94f7, 0x9666a0, {{0x8fe912, 0x8fe92d}, {0x8fe92d, 0x8fe94d}, {0x8fe879, 0x8fe9a8}, {0x8fec66, 0}, {0x8fe9d0, 0}, {0x8fe2b3, 0}, {0x966720, 0}}};
static const picks *K; __attribute__((used)) uint32_t link_keep_to; extern char link_keeps[];
static const int32_t *pairs(int *many) {
  uint32_t a = isaac_r32(K->pairs + link_moved), b = isaac_r32(K->pairs + 4u + link_moved); *many = 0; if (!duo_net_match() || !a || b <= a) return 0;
  *many = (int)((b - a) / 8u); return (const int32_t *)(uintptr_t)a;
}
static int __cdecl k_next(regs *r) {
  int many; const int32_t *p = pairs(&many); uint8_t *who = (uint8_t *)(uintptr_t)r->edi; if (!p) return 0;
  who[8] = (uint8_t)duo_pick_next(p, many, (uint8_t)(r->ebx - r->eax), (int8_t)r->eax, who[9]); r->ebx = (r->ebx & ~0xffu) | who[8]; return 1;
}
static int __cdecl k_there(regs *r) { int many; return (uint8_t)r->ebx >= PICK_OWN && pairs(&many) != 0; }
static int __cdecl k_tainted(regs *r) {
  int many; const int32_t *p = pairs(&many); uint8_t *who = (uint8_t *)(uintptr_t)r->edi; if (!p || who[8] < PICK_OWN) return 0;
  if (duo_pick_there(p, many, who[8], !who[9])) who[9] = !who[9];
  return 1;
}
static int __cdecl k_face(regs *r) { if (*(uint8_t *)(uintptr_t)(r->esi + 8u) >= PICK_OWN) r->ecx = 0; return 0; }
static int __cdecl k_any(regs *r) { int many; const int32_t *p = pairs(&many); if (!p || !duo_pick_any(p, many)) return 0; r->eax = (r->eax & ~0xffu) | 1u; return 1; }
static int __cdecl k_name(regs *r) {
  int many; const int32_t *p = pairs(&many); const uint8_t *who = (const uint8_t *)(uintptr_t)r->esi; char b[64];
  if (!p || !duo_pick_there(p, many, who[8], who[9]) || (GetTickCount() / 2000u) & 1u) return 0;
  uint32_t all = isaac_r32(P->manager + link_moved) + K->configs, one = isaac_r32(all) + 0x148u * (uint32_t)p[2 * (who[8] - PICK_OWN) + (who[9] != 0)]; if (one + 0x148u > isaac_r32(all + 4u)) return 0;
  if (duo_pick_name(b, (const char *)(uintptr_t)(isaac_r32(one + 24u) >= 16u ? isaac_r32(one + 4u) : one + 4u), who[9])) strcpy((char *)(uintptr_t)r->eax, b);
  return 0;
}
static int __cdecl k_back(regs *r) {                        /* the stack as it was: flags, the return address, the argument */
  int many, tainted, place; const int32_t *p = pairs(&many); const uint32_t *stack = (const uint32_t *)(r + 1); if (!p || !(place = duo_pick_place(p, many, (int32_t)r->ecx, &tainted))) return 0;
  *(uint32_t *)(uintptr_t)r->edx = (uint32_t)place; *(uint8_t *)(uintptr_t)stack[1] = (uint8_t)tainted; return 1;
}
__attribute__((used)) int __cdecl link_keep(int tainted, int place) { int many; const int32_t *p = pairs(&many); return p && duo_pick_there(p, many, place, tainted & 0xff); }
__asm__(".text\n.globl _link_keeps\n_link_keeps:\n  pushl %ecx\n  pushl %edx\n  pushl %edx\n  pushl %ecx\n  call _link_keep\n  addl $8, %esp\n  popl %edx\n  popl %ecx\n  testl %eax, %eax\n  jne 1f\n  jmp *_link_keep_to\n1: ret\n");
static const struct { uint8_t len, look, is[7]; int (__cdecl *f)(regs *); } KS[7] = {      /* what is there, up to the first address of the game's */
  {6, 6, {0x88, 0x5f, 0x08, 0x80, 0xfb, 0xff}, k_next}, {5, 5, {0x0f, 0xb6, 0xc3, 0x03, 0xc6}, k_there}, {5, 5, {0x8a, 0x4f, 0x09, 0x84, 0xc9}, k_tainted},
  {10, 7, {0x83, 0x7f, 0x34, 0x00, 0x89, 0x8d, 0x6c}, k_face}, {7, 3, {0x56, 0x57, 0xbf}, k_any}, {5, 5, {0x68, 0x2d, 0x2f, 0x36, 0xff}, k_name}, {5, 5, {0x55, 0x8b, 0xec, 0x51, 0x53}, k_back},
};
static int picks_ok(const picks *k) {
  int32_t r; const uint8_t *c = (const uint8_t *)(uintptr_t)(k->keep + link_moved); memcpy(&r, c + 1, 4); if (*c != 0xe8 || k->keep + 5u + (uint32_t)r != k->keep_to) return 0;
  for (int i = 0; i < 7; ++i) if (memcmp((const void *)(uintptr_t)(k->h[i].at + link_moved), KS[i].is, KS[i].look)) return 0;
  return 1;
}
static int picks_put(const picks *k) {
  static const uint8_t ASK[] = {0x9c, 0x60, 0x54}, THEN[] = {0x83, 0xc4, 0x04, 0x85, 0xc0, 0x75}, BACK[] = {0x61, 0x9d}; enum { EACH = 64 }; DWORD old; uint8_t j[5]; int ok = 1;
  uint8_t *m = VirtualAlloc(NULL, 7 * EACH, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE); if (!m) return 0;
  memset(m, 0xcc, 7 * EACH); K = k; link_keep_to = k->keep_to + link_moved;
  for (int i = 0; i < 7; ++i) {
    uint8_t *c = m + EACH * i; uint32_t at = k->h[i].at + link_moved, n = KS[i].len;
#define NOW ((uint32_t)(uintptr_t)c)
    memcpy(c, ASK, 3); c += 3; jump(c, 0xe8, NOW, (const void *)KS[i].f); c += 5; memcpy(c, THEN, 6); c += 6; *c++ = (uint8_t)(2 + n + 5);
    memcpy(c, BACK, 2); c += 2; memcpy(c, (const void *)(uintptr_t)at, n); c += n; jump(c, 0xe9, NOW, (const void *)(uintptr_t)(at + n)); c += 5;
    memcpy(c, BACK, 2); c += 2; if (k->h[i].to) jump(c, 0xe9, NOW, (const void *)(uintptr_t)(k->h[i].to + link_moved)); else *c = 0xc3;
#undef NOW
  }
  VirtualProtect(m, 7 * EACH, PAGE_EXECUTE_READ, &old); FlushInstructionCache(GetCurrentProcess(), m, 7 * EACH);
  for (int i = 0; i < 7; ++i) { jump(j, 0xe9, k->h[i].at + link_moved, m + EACH * i); ok &= put(k->h[i].at + link_moved, j, 5); }
  jump(j, 0xe8, k->keep + link_moved, link_keeps); return ok & put(k->keep + link_moved, j, 5);
}

/* ---- Epic's rooms --------------------------------------------------- */
/* The game has another way of going online, Epic's, for playing with who does not have Steam: rooms open to anyone, that duo_net.c
 * does not answer for. With mods there is none of it. All that the game asks of Epic's library is answered here, by its name, and
 * nothing gets to it: what gives a result says there is no connection, and the rest gives nothing. */
static int epic_fails(const char *n) {                      /* does it give a result, where nothing would mean that it went well? */
  static const char *const no[] = {"_Initialize", "_Shutdown", "Container", "_CreateLobbySearch", "_CreatePresenceModification", "_Copy", "_Set", "_ToString", "Attribute", "_UpdateLobbyModification", "Packet", "_AcceptConnection"};
  static const char *const all[] = {"_Release", "_SetPresence@"};      /* these give nothing */
  for (unsigned i = 0; i < sizeof all / sizeof *all; ++i) if (strstr(n, all[i])) return 0;
  for (unsigned i = 0; i < sizeof no / sizeof *no; ++i) if (strstr(n, no[i])) return 1;
  return 0;
}
static int __attribute__((stdcall)) epic_starts(const void *o) { (void)o; isaac_log("[mods] Epic's rooms are not used with mods"); return 1; }        /* EOS_NoConnection */
static int no_epic(void) {
  uint8_t *m = (uint8_t *)GetModuleHandleA(NULL); const IMAGE_NT_HEADERS32 *h = (const IMAGE_NT_HEADERS32 *)(m + ((const IMAGE_DOS_HEADER *)m)->e_lfanew); int n = 0, ok = 1; DWORD old;
  const IMAGE_IMPORT_DESCRIPTOR *d = (const IMAGE_IMPORT_DESCRIPTOR *)(m + h->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress);
  for (; d->Name; ++d) if (!_stricmp((const char *)m + d->Name, "EOSSDK-Win32-Shipping.dll")) break;
  if (!d->Name || !d->OriginalFirstThunk) return 0;
  const uint32_t *names = (const uint32_t *)(m + d->OriginalFirstThunk); uint32_t at = (uint32_t)(uintptr_t)m + d->FirstThunk; while (names[n]) ++n;
  uint8_t *c = VirtualAlloc(NULL, 16u * (unsigned)n + 16u, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE); if (!c) return 0;
  for (int i = 0; i < n; ++i) {                             /* mov eax, answer; xor edx, edx; ret, with its arguments: as many as the name says */
    const char *s = names[i] >> 31 ? "" : (const char *)m + names[i] + 2, *k = strrchr(s, '@'); uint8_t *p = c + 16 * i; uint32_t v; if (!k) return 0;
    v = strstr(s, "_EResult_ToString@") ? (uint32_t)(uintptr_t)"no connection" : (uint32_t)epic_fails(s); unsigned a = (unsigned)atoi(k + 1);
    p[0] = 0xb8; memcpy(p + 1, &v, 4); p[5] = 0x31; p[6] = 0xd2; p[7] = 0xc2; p[8] = (uint8_t)a; p[9] = (uint8_t)(a >> 8);
  }
  VirtualProtect(c, 16u * (unsigned)n, PAGE_EXECUTE_READ, &old); FlushInstructionCache(GetCurrentProcess(), c, 16u * (unsigned)n);
  for (int i = 0; i < n; ++i) { uint32_t v = (uint32_t)(uintptr_t)(strstr((const char *)m + names[i] + 2, "_EOS_Initialize@") ? (void *)epic_starts : (void *)(c + 16 * i)); ok &= put(at + 4u * (unsigned)i, &v, 4); }
  return ok && n > 0;
}

/* ---- may it go online? --------------------------------------------- */
static uint8_t *g_was;                                      /* the beginning of the game's own answer, and back to the rest of it */
static int __cdecl may(void) {                              /* not 0: it may not, and the game says why */
  uint32_t m = isaac_r32(P->manager + link_moved), why = m ? isaac_r32(m + g_state) : 0; static uint32_t told = ~0u; int with = duo_mods_ready();
  if (why != told) isaac_log("[mods] what the game says of them: %u", told = why);
  if (why == 2u && with && g_rooms_are_ours) return 0;
  return ((int (__cdecl *)(void))g_was)() & 0xff;
}

/* ---- Steam's tables of scores -------------------------------------- */
typedef uint64_t (THIS *upload_fn)(uint32_t, uint64_t, int, int, const int *, int); typedef uint64_t (THIS *attach_fn)(uint32_t, uint64_t, uint64_t); static uint32_t g_stats;
static uint64_t THIS upload(uint32_t me, uint64_t table, int how, int score, const int *more, int n) { if (duo_mods_any()) { isaac_log("[mods] a score is not sent"); return 0; } return ((upload_fn)(uintptr_t)isaac_r32(isaac_r32(g_stats) + 4u * 30u))(g_stats, table, how, score, more, n); }
static uint64_t THIS attach(uint32_t me, uint64_t table, uint64_t what) { return duo_mods_any() ? 0 : ((attach_fn)(uintptr_t)isaac_r32(isaac_r32(g_stats) + 4u * 31u))(g_stats, table, what); }
/* ISteamUserStats013: all is Steam's, but for UploadLeaderboardScore and AttachLeaderboardUGC, which with mods do nothing. */
uint32_t link_scores(uint32_t real) {
  enum { METHODS = 44 }; typedef struct { uint32_t *table, t[METHODS]; uint8_t code[METHODS * 16]; } front; static front *f; if (!real || !duo_mods_wanted()) return real;
  if (f && g_stats == real) return (uint32_t)(uintptr_t)f;
  DWORD old; if (!f && !(f = VirtualAlloc(NULL, sizeof *f, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE))) return 0;
  VirtualProtect(f, sizeof *f, PAGE_READWRITE, &old); f->table = f->t; g_stats = real;
  for (uint32_t i = 0; i < METHODS; ++i) { uint8_t *c = f->code + 16 * i; uint32_t d = 4 * i; c[0] = 0xb9; memcpy(c + 1, &real, 4); c[5] = 0x8b; c[6] = 0x01; c[7] = 0xff; c[8] = 0xa0; memcpy(c + 9, &d, 4); f->t[i] = (uint32_t)(uintptr_t)c; }
  f->t[30] = (uint32_t)(uintptr_t)upload; f->t[31] = (uint32_t)(uintptr_t)attach;
  VirtualProtect(f, sizeof *f, PAGE_EXECUTE_READ, &old); FlushInstructionCache(GetCurrentProcess(), f, sizeof *f); return (uint32_t)(uintptr_t)f;
}

/* ---- the mods are not the same: what to do ------------------------- */
static DWORD WINAPI box(void *x) { wchar_t *w = x; MessageBoxW(NULL, w, L"TboiDroid Link", MB_OK | MB_ICONINFORMATION | MB_SETFOREGROUND | MB_TOPMOST); free(w); return 0; }
void link_mods_said(void) {
  char b[8192], t[9000]; size_t o = 0; if (!duo_mods_wanted() || !duo_net_mods_said(b, sizeof b)) return;
  isaac_log("[mods] %s", b); char *l = strchr(b, '\n'); if (!l) return;
  *l++ = 0; char *who = strchr(b, '\t'); if (!who) return;
  *who++ = 0; int them = !strcmp(b, "host"); if (them) { char *z = strchr(who, '\t'); if (z) *z = 0; o = (size_t)snprintf(t, sizeof t, "%s could not come in: the mods are not the same.\n", who); } else o = (size_t)snprintf(t, sizeof t, "You could not go in: the mods are not the same.\n");
  for (char *e; l && *l && o < sizeof t; l = e) {
    if ((e = strchr(l, '\n'))) *e++ = 0;
    char *f[4] = {l, "", "", ""}; for (int i = 1; i < 4 && f[i - 1] && (f[i] = strchr(f[i - 1], '\t')); ++i) *f[i]++ = 0;
    for (int i = 0; i < 4; ++i) if (!f[i]) f[i] = "";
    if (!strcmp(f[0], "older")) o = (size_t)snprintf(t, sizeof t, "One of the two has an older version, without playing with mods, or has it turned off.\n");
    else if (!strcmp(f[0], "unread")) o = (size_t)snprintf(t, sizeof t, "One of your mods could not be read. Without that, you cannot play together with mods.\n");
    else if (!strcmp(f[0], "missing")) o += (size_t)snprintf(t + o, sizeof t - o, "\n%s: %s %s", them ? "Not there" : "You do not have", f[1], f[2]);
    else if (!strcmp(f[0], "extra")) o += (size_t)snprintf(t + o, sizeof t - o, "\n%s: %s %s", them ? "Only there, to be turned off" : "Turn it off, the room does not have it", f[1], f[3]);
    else if (!strcmp(f[0], "version")) o += (size_t)snprintf(t + o, sizeof t - o, "\nAnother version: %s (room: %s, %s: %s)", f[1], f[2], them ? "there" : "you", f[3]);
    else if (!strcmp(f[0], "content")) o += (size_t)snprintf(t + o, sizeof t - o, "\nSame name, but not the same files: %s", f[1]);
    else if (!strcmp(f[0], "order")) o += (size_t)snprintf(t + o, sizeof t - o, "\nLoaded in another order, because of the name in metadata.xml: %s (%s: %s)", f[2], them ? "there" : "you", f[3]);
    else if (!strcmp(f[0], "more")) o += (size_t)snprintf(t + o, sizeof t - o, "\nand %s more", f[1]);
  }
  t[sizeof t - 1] = 0; int n = MultiByteToWideChar(CP_UTF8, 0, t, -1, NULL, 0); wchar_t *w = n > 0 ? malloc((size_t)n * sizeof *w) : NULL;
  if (w) { MultiByteToWideChar(CP_UTF8, 0, t, -1, w, n); HANDLE h = CreateThread(NULL, 0, box, w, 0, NULL); if (h) CloseHandle(h); else free(w); }
}

/* ---- all of it, once, when the game first asks Steam for something -- */
/* ours: the two objects that answer for the rooms. Each place is looked at before it is touched; if one is not as it should be,
 * nothing is changed and the game goes on saying no. */
int link_mods(int v22, int lua_ready, uint32_t rooms, uint32_t net) {
  const places *p = v22 ? &P22 : &P20; uint32_t a = p->may + link_moved, s = p->step + link_moved, d = p->draw + link_moved, mg = p->manager + link_moved, t = p->items + link_moved; const uint8_t *c = (const uint8_t *)(uintptr_t)a; int32_t r;
  static const uint8_t A[] = {0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68};
  if (!lua_ready || !rooms || !net) { isaac_log("[mods] no: %d %08x %08x", lua_ready, rooms, net); return 0; }
  if (memcmp(c, A, 6) || c[0x29] != 0x8b || c[0x2a] != 0x0d || memcmp(c + 0x2b, &mg, 4) || c[0x2f] != 0x8b || c[0x30] != 0x81) { isaac_log("[mods] no: the game is not as expected"); return 0; }
  if (*(const uint8_t *)(uintptr_t)s != 0xe8 || (memcpy(&r, (const void *)(uintptr_t)(s + 1), 4), s + 5 + (uint32_t)r != p->step_to + link_moved)) { isaac_log("[mods] no: the step is not there"); return 0; }
  if (*(const uint8_t *)(uintptr_t)d != 0xe8 || (memcpy(&r, (const void *)(uintptr_t)(d + 1), 4), d + 5 + (uint32_t)r != p->draw_to + link_moved)) { isaac_log("[mods] no: the drawing is not there"); return 0; }
  if (*(const uint8_t *)(uintptr_t)t != 0xe8 || (memcpy(&r, (const void *)(uintptr_t)(t + 1), 4), t + 5 + (uint32_t)r != p->items_to + link_moved)) { isaac_log("[mods] no: the items are not there"); return 0; }
  static const uint8_t G[] = {0x51, 0x56, 0x57, 0x8b, 0xf1, 0xe8}; if (memcmp((const void *)(uintptr_t)(p->again + link_moved), G, 6)) { isaac_log("[mods] no: reading them again is not there"); return 0; }
  static const uint8_t R[] = {0x53, 0x8b, 0xdc, 0x83, 0xec, 0x08}, E[] = {0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68}; if (memcmp((const void *)(uintptr_t)(p->run + link_moved), R, 6) || memcmp((const void *)(uintptr_t)(p->effects + link_moved), E, 6)) { isaac_log("[mods] no: what comes after reading them is not there"); return 0; }
  /* a mod that fails as it leaves, to be read again: nobody expects that error, and the game closed. It goes on with the next one */
  static const uint8_t F[] = {0x83, 0xec, 0x28, 0x8b, 0xcc}, T[] = {0x8b, 0x3f, 0x68}; if (memcmp((const void *)(uintptr_t)(p->fail + link_moved), F, 5) || memcmp((const void *)(uintptr_t)(p->fail_to + link_moved), T, 3)) { isaac_log("[mods] no: how they leave is not there"); return 0; }
  /* what is kept by number: the five places are together, and each has to be what it was */
  static const char *N[] = {"luaL_ref", "lua_rawgeti", "luaL_unref", "lua_close"}; static const uint32_t A4[] = {0x34, 0x30, 0x2c, 0xc}; HMODULE dll = GetModuleHandleA("Lua5.3.3r.dll");
  for (int i = 0; i < 4; ++i) if (isaac_r32(p->buffer + link_moved - A4[i]) != (uint32_t)(uintptr_t)GetProcAddress(dll, N[i])) { isaac_log("[mods] no: %s is not there", N[i]); return 0; }
  if (isaac_r32(p->data + link_moved) != p->data_is + link_moved) { isaac_log("[mods] no: the data of the creatures are not there"); return 0; }
  uint32_t w = p->who + link_moved; if (isaac_r32(w) != p->gone + link_moved) { isaac_log("[mods] no: the characters are not there"); return 0; }
  const picks *k_ = v22 ? &K22 : &K20; if (!picks_ok(k_)) { isaac_log("[mods] no: the room is not as expected"); return 0; }
  uint32_t *f = (uint32_t *)(uintptr_t)(p->file + link_moved), *b = (uint32_t *)(uintptr_t)(p->buffer + link_moved); HMODULE l = GetModuleHandleA("Lua5.3.3r.dll"); void *lf = (void *)GetProcAddress(l, "luaL_loadfilex"), *lb = (void *)GetProcAddress(l, "luaL_loadbufferx");
  if (*f != (uint32_t)(uintptr_t)lf || *b != (uint32_t)(uintptr_t)lb) { isaac_log("[mods] no: Lua is not there"); return 0; }
  if (!(g_was = VirtualAlloc(NULL, 16, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE))) return 0;
  uint8_t k[5]; DWORD old; memcpy(g_was, c, 5); jump(g_was + 5, 0xe9, (uint32_t)(uintptr_t)(g_was + 5), (const void *)(uintptr_t)(a + 5)); VirtualProtect(g_was, 16, PAGE_EXECUTE_READ, &old); FlushInstructionCache(GetCurrentProcess(), g_was, 16);
  memcpy(&g_state, c + 0x31, 4); s_file = lf; s_buffer = lb; link_step_to = p->step_to + link_moved; link_draw_to = p->draw_to + link_moved; P = p; uint32_t v; int ok = 1;
  jump(k, 0xe8, s, link_steps); ok &= put(s, k, 5); jump(k, 0xe8, d, link_draws); ok &= put(d, k, 5); jump(k, 0xe8, t, (const void *)items); ok &= put(t, k, 5);
  v = (uint32_t)(uintptr_t)l_file; ok &= put((uint32_t)(uintptr_t)f, &v, 4); v = (uint32_t)(uintptr_t)l_buffer; ok &= put((uint32_t)(uintptr_t)b, &v, 4);
  { void *mine[] = {(void *)link_ref, (void *)link_rawgeti, (void *)link_unref, (void *)link_close}; for (int i = 0; i < 4; ++i) { v = (uint32_t)(uintptr_t)mine[i]; ok &= put(p->buffer + link_moved - A4[i], &v, 4); } }
  s_data = (data_fn)(uintptr_t)(p->data_is + link_moved); v = (uint32_t)(uintptr_t)data; ok &= put(p->data + link_moved, &v, 4);
  s_gone = (gone_fn)(uintptr_t)(p->gone + link_moved); v = (uint32_t)(uintptr_t)gone; ok &= put(w, &v, 4);
  jump(k, 0xe9, p->fail + link_moved, (const void *)(uintptr_t)(p->fail_to + link_moved)); ok &= put(p->fail + link_moved, k, 5);
  if (ok) ok = picks_put(k_);
  if (ok && !no_epic()) { isaac_log("[mods] no: Epic's rooms are not where they were"); ok = 0; }
  if (ok) { g_rooms_are_ours = 1; jump(k, 0xe9, a, (const void *)may); ok = put(a, k, 5); }                     /* the last, when the rest is in its place */
  isaac_log(ok ? "[mods] friends with the same mods can play together" : "[mods] something could not be put in its place"); return ok;
}
