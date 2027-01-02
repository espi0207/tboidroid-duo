/* TboiDroid Duo, Copyright (C) 2026 espi0207 <https://github.com/espi0207/tboidroid-duo>
 * SPDX-License-Identifier: GPL-3.0-only */
/* TboiDroid Duo: runs the player's own isaac-ng.exe, translated on the device (traductor/, libtrad.a).
 *
 * This file has none of the game's code: it is the table of what has been translated, by address, the way in and out of
 * it (calls, imported Windows functions, longjmp) and the hooks: places of the program where the port does something of
 * its own first. Every translated function is `void f(CpuState *)`: registers in the state, guest return address on top
 * of the guest stack; its `ret` leaves the address in EIP. A call from one to another goes through a slot. */
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "duo_where.h"
#include "isaac_host.h"
#include "dispatch_tbl.h"
#include "duo_draw.h"
#include "duo_pick.h"
#include "duo_again.h"
#include "duo_pixels.h"
#include "duo_pictures.h"

typedef void (*guest_fn)(CpuState *restrict, uint32_t va);

/* the translator (traductor/trad/src/game.rs) */
void td_init(const uint8_t *segs, size_t len, const uint32_t *hooks, size_t n);
uint32_t td_total(void), td_progress(void);
int td_make(const char *path, uint32_t threads);
int td_load(const char *path, const uint64_t *syms, void (*add)(uint32_t, const uint8_t *), void (*slot)(uint32_t, uint32_t));
const uint8_t *td_one(uint32_t va, void (*slot)(uint32_t, uint32_t));
void td_why(char *buf, size_t cap);

extern uint32_t recomp_jmp_pending;
void recomp_run_pending(CpuState *restrict cpu);
void recomp_call_indirect(CpuState *restrict s, uint32_t target);

static guest_fn *g_fn;                 /* by address - G_TEXT_LO; pages nobody touches cost nothing */
static guest_fn g_slot[65536];         /* one for each address called directly */
static uint32_t *g_slot_va;
static uint32_t g_slots;
static uint32_t g_count, g_late, g_calls;
const uint32_t g_dva[1] = {0}, g_ndispatch = 0;   /* recomp_rt.c's profile: nothing here */
uint32_t g_reentry_eip;
extern struct CpuState *recomp_last_cpu;      /* for the crash report */

uint32_t jit_functions(void) { return g_count; }
static double now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }

/* ---- hooks ------------------------------------------------------- */
#define R32(a) (*(uint32_t *)isaac_g(a))
#define ARG(n) R32(s->ESP + 4u + 4u * (n))
static int ret(CpuState *s, uint32_t n) { s->EIP = R32(s->ESP); s->ESP += 4u + n; return 1; }

extern volatile int isaac_duo_hide_pickups, isaac_duo_hide_boss, isaac_duo_hide_hands;
uint32_t isaac_duo_text(uint32_t, uint32_t);
int isaac_duo_old_file(uint32_t), isaac_duo_only_bundled_mods(void);
void isaac_duo_set_language(uint32_t);
void isaac_hook_anm2_text(uint32_t esp), isaac_hook_stream_path(uint32_t esp);
int isaac_render_gate(void); void isaac_render_skipped(CpuState *restrict s); int isaac_archive_verify_on(void);

/* What the lower screen shows is not drawn above: these calls, from those places, do nothing. */
static int skip(CpuState *s, int on, uint32_t lo, uint32_t hi, uint32_t n) { uint32_t ra; return on && (ra = R32(s->ESP)) >= lo && ra < hi ? ret(s, n) : 0; }
#define SKIP(name, flag, lo, hi, n) static int name(CpuState *s) { return skip(s, flag, lo, hi, n); }
SKIP(h_pick_c, isaac_duo_hide_pickups, 0x9bbb04u, 0x9bc4dfu, 0xcu)
SKIP(h_pick_font, isaac_duo_hide_pickups, 0x9bbb04u, 0x9bc4dfu, 0x1cu)
SKIP(h_map, isaac_duo_hide_pickups, 0x9bb7f5u, 0x9bb7f6u, 0u)
SKIP(h_boss, isaac_duo_hide_boss, 0x9bb78eu, 0x9bb78fu, 4u)
SKIP(h_hand18, isaac_duo_hide_hands, 0x9be740u, 0x9bf16fu, 0x18u)
SKIP(h_hand14, isaac_duo_hide_hands, 0x9be740u, 0x9bf16fu, 0x14u)
SKIP(h_handc, isaac_duo_hide_hands, 0x9be740u, 0x9bf16fu, 0xcu)
static int h_text(CpuState *s) { s->ESI = isaac_duo_text(s->EAX, s->ESI); return 0; }
static int h_old_file(CpuState *s) { if (!isaac_duo_old_file(s->ECX)) return 0; s->EAX = 0xd00dd00du; return ret(s, 0); }
static int h_mods_ok(CpuState *s) { (void)s; return isaac_duo_only_bundled_mods(); }
/* Playing together (duo_net.c): always as with Steam, never through Epic's servers, and so without asking about them. */
static int h_service(CpuState *s) { if (ARG(0) == 3u) ARG(0) = 2u; return 0; }
/* It does not let anyone with mods in. The two the port gets along with only draw: they are let in. The rest, if the player
 * has asked for it: here rooms are only the port's own, and who comes in has to have the same ones (duo_net.c). */
int duo_mods_ready(void);
static int h_online_mods(CpuState *s) { int with = duo_mods_ready(); if (!with && !isaac_duo_only_bundled_mods()) return 0; s->EAX &= ~0xffu; return ret(s, 0); }
static int h_cross(CpuState *s) { uint32_t m = R32(0xc9b194u); (void)s; if (m && !R32(m + 0x2a6ccu)) R32(m + 0x2a6ccu) = 1u; return 0; }
/* The game gives each player a place on the screen: the first is who holds this device, also when playing with others. */
volatile int isaac_duo_mine = -1;
static int h_place(CpuState *s) { if (!s->ESI) isaac_duo_mine = (int)R32(s->EDI + 0x161cu); return 0; }
static int h_language(CpuState *s) { isaac_duo_set_language(s->ESI); return 0; }

/* The port's own, from before Duo: what each does is told in lift_patches.py. */
static int h_read_only(CpuState *s) { s->EBX &= ~0xffu; return 1; }
/* Each turn of the game's loop is a step of the game and then the drawing. With others who have mods too (duo_same.h), what a mod
 * asks for in a step has to be the same for all: the step's number is the one the game counts for them, in its NetManager. */
static int g_step, g_shared;                                /* shared: a game with others and mods has been played */
unsigned long long duo_net_match(void); void isaac_guest_call(uint32_t va, CpuState *restrict cpu);
static duo_again g_again; volatile int isaac_duo_reading;  /* the mods are being read again (duo_again.h) */
static int with_others(void) { uint32_t m = R32(0xc9b194u); return m && R32(m + 0x4b6a8u) != R32(m + 0x4b6acu); }
static duo_hush g_hush;
static void hush(int on) { uint32_t e = R32(0xc9a614u), w = e ? R32(e) : 0; unsigned *heard = w ? (unsigned *)isaac_g(w) : NULL; if (on) duo_hush_on(&g_hush, heard); else duo_hush_off(&g_hush, heard); }
static double g_turn; static int g_spent;                      /* when this turn of the loop began; whether it has waited here what it had to */
/* As the game does when a mod is turned on or off in its menu: it reads them, and then the player's run of that save again. And the
 * drawings of the mods' effects, which go with the mods, are made again as its order for the effects does (reloadshaders): it only
 * makes them by itself when the screen changes, and without them the next game ended at its first drawing. */
static void order(CpuState *s, uint32_t va, uint32_t self, uint32_t what) { CpuState c = *s; c.ESP = ((s->ESP - 0x100u) & ~15u) - 4u; R32(c.ESP) = 0; R32(c.ESP + 4u) = what; c.ECX = self; isaac_guest_call(va, &c); }
static int h_step(CpuState *s) {
  uint32_t m = R32(0xc9b194u); g_step = 1; g_spent = 0; g_turn = now_ms(); hush(0); if (!m || !duo_again_now(&g_again, duo_net_match(), with_others(), R32(0xc9b9a4u) != 0)) return 0;
  double from = now_ms(); isaac_duo_reading = 1; order(s, 0x904390u, m + 0x2a990u, 0); isaac_duo_reading = 0;
  order(s, 0x970550u, m, R32(m + 0x10u)); order(s, 0x9033f0u, m + 0x2a990u, 0);
  isaac_log("[mods] read again %s, in %.0f ms", g_again.of ? "for the room" : "after the room", now_ms() - from); return 0;
}
int duo_same_now(long long *frame, long long *match) {
  static uint32_t last = ~0u; static long long is; uint32_t m = R32(0xc9b194u);
  if (isaac_duo_reading) { *frame = 0; *match = (long long)g_again.of; return g_again.of ? 3 : 0; }
  if (!with_others()) { last = ~0u; return 0; }
  uint32_t f = R32(m + 0x4b6b4u);
  if (f != last) { last = f; is = (long long)duo_net_match(); }
  *frame = f; *match = is; if (is) g_shared = 1;
  return !is ? 0 : g_step ? 2 : 1;
}
/* Before each room, when playing together, the game copies how many the player has of each item to a table with places for its own
 * 733, without looking at how many there are: with a mod's items it goes over what comes after, which is where it keeps its Manager.
 * Here, about to copy them (ESP: where to, from where, bytes): the ones that fit. What it does with them is for its own items. */
static int h_items(CpuState *s) { if (R32(s->ESP + 8u) > 0xb74u) R32(s->ESP + 8u) = 0xb74u; return 0; }
/* Before reading the mods again each one is told that it goes, and what it does then may fail. The game ends there, as nobody expects
 * an error at that point: a PC ends too, but there it is the player who asks for it, and here it is the room. It goes on with the next
 * mod. ESI: the Lua state, with the error on top. */
const char *duo_lua_why(uint32_t esp, uint32_t lua);
static int h_unload(CpuState *s) { isaac_log("[mods] a mod failed as it was leaving, and it goes on: %.300s", duo_lua_why(s->ESP, s->ESI)); return 1; }
/* In the room, with mods: the arrows go on to the mods' characters (duo_pick.h). EDI is who chooses, with the place at 8 and tainted at 9;
 * AL is which way, and BL the place it has just been added to. */
static const int32_t *pick_pairs(int *many) {
  uint32_t a = R32(0xc9f0dcu), b = R32(0xc9f0e0u); *many = 0; if (!duo_net_match() || !a || b <= a) return 0;
  *many = (int)((b - a) / 8u); return (const int32_t *)isaac_g(a);
}
static int h_pick(CpuState *s) {
  int many; const int32_t *p = pick_pairs(&many); if (!p) return 0;
  uint8_t *who = (uint8_t *)isaac_g(s->EDI); who[8] = (uint8_t)duo_pick_next(p, many, (uint8_t)(s->EBX - s->EAX), (int8_t)s->EAX, who[9]);
  s->EBX = (s->EBX & ~0xffu) | who[8]; return 1;
}
static int h_pick_there(CpuState *s) { int many; return (uint8_t)s->EBX >= PICK_OWN && pick_pairs(&many) != 0; }
static int h_pick_tainted(CpuState *s) {
  int many; const int32_t *p = pick_pairs(&many); uint8_t *who = (uint8_t *)isaac_g(s->EDI); if (!p || who[8] < PICK_OWN) return 0;
  if (duo_pick_there(p, many, who[8], !who[9])) who[9] = !who[9];
  return 1;
}
/* the button that turns to the tainted ones works only if the player has one of the game's: also if a mod brings one */
static int h_pick_any(CpuState *s) {
  int many; const int32_t *p = pick_pairs(&many); if (!p || !duo_pick_any(p, many)) return 0;
  s->EAX = (s->EAX & ~0xffu) | 1u; return ret(s, 0);
}
/* every frame the room looks at whether who is chosen (EDX, tainted in CL) can be, by the game's own list, and if not it goes on to the next */
static int h_pick_keep(CpuState *s) { int many; const int32_t *p = pick_pairs(&many); return p && duo_pick_there(p, many, (int)s->EDX, (uint8_t)s->ECX); }
static int h_pick_face(CpuState *s) { if (*(uint8_t *)isaac_g(s->ESI + 8u) >= PICK_OWN) s->ECX = 0; return 0; }      /* the game has no picture of them there */
/* Back in the room after a game: the place of character ECX goes to EDX, and whether it is a tainted one to the argument. The game looks only among its own. */
static int h_pick_back(CpuState *s) {
  int many, tainted, place; const int32_t *p = pick_pairs(&many); if (!p || !(place = duo_pick_place(p, many, (int32_t)s->ECX, &tainted))) return 0;
  R32(s->EDX) = (uint32_t)place; *(uint8_t *)isaac_g(R32(s->ESP + 4u)) = (uint8_t)tainted; return ret(s, 0);
}
/* the name under each one of the room, EAX, in the game's own place for it: by turns the player's and the character's */
static int h_pick_name(CpuState *s) {
  int many; const int32_t *p = pick_pairs(&many); const uint8_t *who = (const uint8_t *)isaac_g(s->ESI); struct timespec t; char b[64];
  if (!p || !duo_pick_there(p, many, who[8], who[9])) return 0;
  clock_gettime(CLOCK_MONOTONIC, &t); if ((t.tv_sec / 2) & 1) return 0;
  uint32_t all = R32(0xc9b194u) + 0x2a948u, one = R32(all) + 0x148u * (uint32_t)p[2 * (who[8] - PICK_OWN) + (who[9] != 0)]; if (one + 0x148u > R32(all + 4u)) return 0;
  if (duo_pick_name(b, (const char *)isaac_g(R32(one + 24u) >= 16u ? R32(one + 4u) : one + 4u), who[9])) strcpy((char *)isaac_g(s->EAX), b);
  return 0;
}
/* When somebody goes, or the games come apart, the game destroys their character; but mods keep the characters they have seen and go
 * on asking them things, and the game closed. After playing with others and mods, a character is left as it is: 12 KB each. */
static int h_gone(CpuState *s) { if (!g_shared) return 0; s->EAX = s->ECX; return ret(s, 4); }
/* The game's own screenshots, to a file: after two players' games have come apart, before it puts them back together, and with a
 * key. It asks Windows' C++ library for something that is not here, and closed. Nobody would see them: there are none. */
static int h_shot(CpuState *s) { return ret(s, 0); }
/* With others and mods, one drawing for each step (duo_draw.h); going round without one, what a drawing does besides is done here. */
void isaac_audio_pump(const CpuState *s); void isaac_threads_slice(CpuState *s);
static int again(CpuState *s, int *how) {
  static duo_draw d; static duo_pace p; static long long at = -1; long long f = 0, m = 0; *how = duo_same_now(&f, &m); hush(0);
  int now = duo_draw_now(&d, now_ms(), *how, f); if (*how && f != at) { at = f; duo_pace_step(&p, g_turn); } if (now) { if (now == 2) hush(1); return 0; }
  isaac_audio_pump(s); isaac_threads_slice(s); g_spent = 1; usleep((useconds_t)(duo_pace_left(&p, now_ms()) * 1000)); return 1;
}
/* a slow device leaves out a drawing now and then; not with others and mods, as it would be one less than theirs */
/* the game's own limiter, which fills each turn up to 1/60 s: not one that has waited already */
static int h_limit(CpuState *s) { (void)s; return g_spent; }
static int h_render(CpuState *s) { int how; g_step = 0; if (again(s, &how)) return 1; if (!isaac_render_gate() || how) return 0; isaac_render_skipped(s); return 1; }
static int h_mod_path(CpuState *s) { while (s->ESI && *(uint8_t *)isaac_g(s->ESI) == '/') ++s->ESI; return 0; }
static int h_verify(CpuState *s) { if (isaac_archive_verify_on()) return 0; s->ESP += 0xcu; s->EDI = R32(s->EBP - 0xe6cu); return 1; }
static int h_anm2(CpuState *s) { isaac_hook_anm2_text(s->ESP); return 0; }
static int h_stream(CpuState *s) { isaac_hook_stream_path(s->ESP); return 0; }

/* Libraries anyone can read the source of (zlib, miniz, libpng, stb_vorbis, libvorbis, the C runtime), in native code. */
int isaac_fast_tinfl_ok(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t), isaac_fast_tinfl(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
int isaac_fast_inflate_ring_ok(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t), isaac_fast_inflate_ring(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
int isaac_fast_imdct_r_loop_ok(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t *, uint32_t *); void isaac_fast_imdct_r_loop(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
int isaac_fast_inverse_mdct_ok(uint32_t, uint32_t, uint32_t, uint32_t); void isaac_fast_inverse_mdct(uint32_t, uint32_t, uint32_t, uint32_t);
int isaac_fast_vorbis_bitrev_ok(uint32_t, uint32_t);
int64_t isaac_fast_x87_trunc_i64(double); int32_t isaac_fast_x87_trunc_i32(double);
static int h_tinfl(CpuState *s) { if (!isaac_fast_tinfl_ok(s->ECX, s->EDX, ARG(0), ARG(1), ARG(2), ARG(3), ARG(4))) return 0; s->EAX = (uint32_t)isaac_fast_tinfl(s->ECX, s->EDX, ARG(0), ARG(1), ARG(2), ARG(3), ARG(4)); return ret(s, 0); }
static int h_inflate(CpuState *s) { if (!isaac_fast_inflate_ring_ok(s->ECX, s->EDX, ARG(0), ARG(1), ARG(2), ARG(3))) return 0; s->EAX = (uint32_t)isaac_fast_inflate_ring(s->ECX, s->EDX, ARG(0), ARG(1), ARG(2), ARG(3)); return ret(s, 0); }
static int h_imdct_loop(CpuState *s) { uint32_t lo = 0, len = 0; if (!isaac_fast_imdct_r_loop_ok(s->ECX, s->EDX, ARG(0), ARG(1), ARG(2), ARG(3), &lo, &len)) return 0; isaac_fast_imdct_r_loop(s->ECX, s->EDX, ARG(0), ARG(1), ARG(2), ARG(3)); return ret(s, 0); }
static int h_imdct(CpuState *s) { if (!isaac_fast_inverse_mdct_ok(s->ECX, s->EDX, ARG(0), ARG(1))) return 0; isaac_fast_inverse_mdct(s->ECX, s->EDX, ARG(0), ARG(1)); return ret(s, 0); }
static const uint8_t *span(uint32_t va, uint64_t len) { return va && isaac_is_guest_va(va) && (len < 2u || (va + len - 1u <= 0xffffffffu && isaac_is_guest_va((uint32_t)(va + len - 1u)))) ? isaac_g(va) : NULL; }
static int h_adler(CpuState *s) { const uint8_t *p = span(ARG(1), ARG(2)); if (!p) return 0; s->EAX = duo_adler(ARG(0), p, ARG(2)); return ret(s, 0); }
static int h_crc(CpuState *s) { const uint8_t *p = span(s->EDX, ARG(0)); return p && duo_crc(s->ECX, p, ARG(0), &s->EAX) ? ret(s, 0) : 0; }
static int h_unfilter(CpuState *s) {                    /* png_read_filter_row: png_row_info has the row's bytes at 4, the bits of a pixel at 0xb */
  const uint8_t *info = span(s->EDX, 12); if (!info || ARG(2) > 4u) return 0;
  uint32_t len = R32(s->EDX + 4u), bpp = (info[0xb] + 7u) >> 3; uint8_t *row = (uint8_t *)span(ARG(0), len); if (!row || !len || !bpp) return 0;
  duo_unfilter(row, span(ARG(1), len), len, bpp, ARG(2)); return ret(s, 0);
}
static int h_alpha(CpuState *s) {                       /* a picture's colours times their alpha: ECX the pixels, EDX rows, of ARG(0); two tables */
  uint64_t n = (uint64_t)s->EDX * ARG(0); uint8_t *p = (uint8_t *)span(s->ECX, n * 4u); if (!p || n > 0x10000000u) return 0;
  duo_alpha(p, (uint32_t)n, isaac_g(*(uint8_t *)isaac_g(0xc9f954u) & 8u ? 0xc4b830u : 0xc3b830u)); return ret(s, 0);
}
/* The game's PNG reader (0xa84980), when all is ready to read the rows: a picture of its archives that was kept (duo_pictures.h) is
 * put in its place, and neither the rows, nor the alpha, nor the end of the file are gone through. DUO_PICTURES=0: no; =2: they
 * are, to see that it is the same. */
static struct { duo_pic_key key; const uint8_t *had, *up; duo_pic *pic; uint32_t len, ebp; } g_reads;
static int g_pics = -1; static uint32_t g_pics_had, g_pics_read, g_pics_wrong, g_pics_small;
static int h_pic_rows(CpuState *s) {
  memset(&g_reads, 0, sizeof g_reads);
  if (g_pics < 0) { const char *e = getenv("DUO_PICTURES"); g_pics = e ? atoi(e) : 1; }
  uint32_t file = R32(s->EBP + 8u), image = R32(s->EBP - 0x40u), px = R32(s->EBP - 0x34u);
  if (!g_pics || R32(s->EBP - 0x24u) != 4u || !span(file, 16) || R32(file) != 0xbc59c0u || !span(R32(file + 0xcu), 24)) return 0;
  duo_pic_key k = { .entry = R32(file + 0xcu), .w = R32(image + 0x18u), .h = R32(image + 0x1cu), .flags = *(uint8_t *)isaac_g(0xc9f954u) };
  uint64_t len = (uint64_t)k.w * k.h * 4u; uint8_t *to = (uint8_t *)span(px, len);
  if (!to || !len || len > DUO_PIC_MOST) return 0;
  memcpy(k.record, isaac_g(k.entry), sizeof k.record);
  g_reads.key = k; g_reads.len = (uint32_t)len; g_reads.ebp = s->EBP; g_reads.pic = duo_pic_find(&k, (uint32_t)len); g_reads.had = g_reads.pic ? g_reads.pic->px : NULL;
  if (!g_reads.had) { ++g_pics_read; return 0; }
  ++g_pics_had;
  if (g_pics == 2) return 0;
  memcpy(to, g_reads.had, len); return 1;
}
static int pic_put(CpuState *s) { return g_reads.had && g_reads.ebp == s->EBP && g_pics != 2; }
static int h_pic_alpha(CpuState *s) { return pic_put(s); }
static int h_pic_keep(CpuState *s) {
  if (!g_reads.len || g_reads.ebp != s->EBP) return 0;
  const uint8_t *px = span(R32(s->EBP - 0x34u), g_reads.len); if (!px) return 0;
  g_reads.up = px;                                      /* the next thing the game does is to give it to a texture */
  if (pic_put(s)) return 0;
  if (!g_reads.had) g_reads.pic = duo_pic_put(&g_reads.key, px, g_reads.len);
  else if (memcmp(px, g_reads.had, g_reads.len)) fprintf(stderr, "[jit] picture %08x is not as it was kept (%u)\n", g_reads.key.entry, ++g_pics_wrong);
  if (g_pics == 2 && !((g_pics_had + g_pics_read) % 500u)) fprintf(stderr, "[jit] pictures: %u kept, %u read, %u small, %u wrong, %u KB\n", g_pics_had, g_pics_read, g_pics_small, g_pics_wrong, (unsigned)(duo_pic_bytes() >> 10));
  return 0;
}
static int h_pic_end(CpuState *s) { int put = pic_put(s); memset(&g_reads, 0, sizeof g_reads); return put; }
/* host_gl_lazy.c, about these pixels: 1, this is their small form; 2, they do not get small; 0, it is not known */
int duo_pic_code(const uint8_t *px, uint32_t npix, const uint8_t **code, size_t *len, int *gray) {
  const duo_pic *p = g_reads.up == px && g_reads.len == npix * 4u ? g_reads.pic : NULL;
  if (!p || !p->coded || g_pics == 2) return 0;
  *code = p->code; *len = p->codelen; *gray = p->gray; return p->coded;
}
void duo_pic_code_is(const uint8_t *px, uint32_t npix, const uint8_t *code, size_t len, int gray) {
  duo_pic *p = g_reads.up == px && g_reads.len == npix * 4u ? g_reads.pic : NULL;
  if (!p) return;
  if (g_pics == 2 && p->coded) { ++g_pics_small; if (p->coded == 1 ? !code || p->codelen != len || p->gray != gray || memcmp(p->code, code, len) : code != NULL) fprintf(stderr, "[jit] picture %08x: its small form is not as it was kept (%u)\n", p->key.entry, ++g_pics_wrong); }
  duo_pic_code_put(p, code, (uint32_t)len, gray);
}
static int h_bitrev(CpuState *s) { return isaac_fast_vorbis_bitrev_ok(s->ECX, s->EDX) ? 0 : ret(s, 0); }
static double st0_pop(CpuState *s) { double d; memcpy(&d, s->ST0, 8); memcpy(s->ST0, s->ST1, 10); memcpy(s->ST1, s->ST2, 10); memcpy(s->ST2, s->ST3, 10); memcpy(s->ST3, s->ST4, 10); memcpy(s->ST4, s->ST5, 10); memcpy(s->ST5, s->ST6, 10); memcpy(s->ST6, s->ST7, 10); return d; }
static int h_to_i32(CpuState *s) { s->EAX = (uint32_t)isaac_fast_x87_trunc_i32(st0_pop(s)); return ret(s, 0); }
static int h_to_i64(CpuState *s) { uint64_t v = (uint64_t)isaac_fast_x87_trunc_i64(st0_pop(s)); s->EAX = (uint32_t)v; s->EDX = (uint32_t)(v >> 32); s->ECX = s->ESP; return ret(s, 0); }

/* address, where the code goes on when the hook gives 1 (0: it returns to its caller), the hook */
/* What the mods ask the game most, without the translator (duo_lua_fast.h): what is an object of, for all the game's functions that
 * Lua calls (ECX: Lua, EDX: the place; the class, and whether one that cannot be changed will do), and to look a name up in it. */
void *duo_lua_object(uint32_t esp, uint32_t lua, int at, uint32_t of, uint32_t ours, int fixed_too);
static int h_object(CpuState *s) {
  void *is = duo_lua_object(s->ESP, s->ECX, (int)s->EDX, R32(s->ESP + 4u), 0xca5570u, (uint8_t)R32(s->ESP + 8u) != 0);
  if (!is) return 0;
  s->EAX = isaac_va(is); return ret(s, 0);
}
/* Entity:GetData (EBX, the creature): its data, if they are of a Lua that is gone (duo_lua_refs.h), are none: it is given new ones */
int duo_lua_ref_old(int ref);
static int h_data(CpuState *s) { uint32_t d = R32(s->EBX + 0x408u); if (d && duo_lua_ref_old((int)R32(d + 4u))) R32(s->EBX + 0x408u) = 0; return 0; }
int duo_lua_looks_up(uint32_t va) { return va == 0x866620u; }
/* In Greed some objects (Dead Bird, Infestation, The Black Bean, Spiderbaby, Varicose Veins, Camo Undies) act only once every so many seconds, and the
 * game counts them with the device's own clock: with others, each device allowed it in a step of its own and the games went apart. With others the
 * seconds are steps, thirty to a second, far from zero as the clock is: the first time has to be allowed. Alone, the clock. */
static uint32_t steps_ms(void) { return 10000000u + (uint32_t)(R32(R32(0xc9b194u) + 0x4b6b4u) * 100ull / 3u); }
static int h_ms(CpuState *s) {
  uint32_t from = R32(s->ESP);
  if (from < 0x77cf0cu || from > 0x78e03bu + 5u || !with_others()) return 0;
  s->EAX = steps_ms(); s->EDX = 0; return ret(s, 0);
}
static int h_shot_at(CpuState *s) { if (with_others()) s->ESI = steps_ms(); return 0; }   /* when one last aimed, for Camo Undies */
/* Memory the game has just been given (EAX, ESI bytes). Some of its objects are born with a field that nobody fills in, and it keeps whatever that
 * memory had: in a weapon, whether Marked puts its target, and in the one of Spirit Sword, how long until it can shoot its beam again. Each device
 * had something else there, the more so with mods, and the games went apart. With others, new memory is empty, as it is for all. */
static int h_fresh(CpuState *s) { if (with_others()) memset(isaac_g(s->EAX), 0, s->ESI); return 0; }
static const struct hook { uint32_t va, to; int (*f)(CpuState *); } HOOKS[] = {
  {0x40b2f0u, 0, h_pick_c}, {0x40b390u, 0, h_pick_c}, {0xa34d10u, 0, h_pick_font}, {0x9a5b90u, 0, h_map}, {0x9a2c60u, 0, h_boss},
  {0x84de60u, 0, h_hand18}, {0x84fa90u, 0, h_hand14}, {0x84fc60u, 0, h_handc},
  {0xa40b86u, 0, h_text}, {0xa40df1u, 0, h_text}, {0xa2f730u, 0, h_old_file}, {0x96f5f9u, 0x96f654u, h_mods_ok}, {0x96a400u, 0, h_language},
  {0xa432f0u, 0, h_service}, {0x998901u, 0, h_cross}, {0x9215e0u, 0, h_online_mods}, {0x9c0024u, 0, h_place},
  {0x93ee74u, 0x93ee77u, h_read_only}, {0x94696cu, 0, h_step}, {0xa2f7b0u, 0, h_ms}, {0x78397cu, 0, h_shot_at}, {0xa84836u, 0, h_fresh}, {0x9469cdu, 0x9468b1u, h_limit}, {0x92e810u, 0, h_items}, {0x87aac1u, 0x87aa3au, h_unload}, {0x75ce70u, 0, h_gone},
  {0x8f7fc2u, 0x8f7fddu, h_pick}, {0x8f7fddu, 0x8f7ffdu, h_pick_there}, {0x8f7f29u, 0x8f8058u, h_pick_tainted}, {0x8f8316u, 0, h_pick_face}, {0x8f2ba7u, 0x8f2bbbu, h_pick_keep}, {0x8f7963u, 0, h_pick_name}, {0x95f5c0u, 0, h_pick_back}, {0x8f8080u, 0, h_pick_any}, {0x9ff1e0u, 0, h_shot}, {0x946971u, 0x946976u, h_render}, {0xa30d88u, 0, h_mod_path}, {0xa3190du, 0xa319e1u, h_verify},
  {0x865e70u, 0, h_object}, {0x6bcd0bu, 0, h_data}, {0x410043u, 0, h_anm2}, {0xa314c0u, 0, h_stream},
  {0xaa6890u, 0, h_tinfl}, {0xafc8e0u, 0, h_inflate}, {0xac42f0u, 0, h_imdct_loop}, {0xac4920u, 0, h_imdct}, {0xacecf0u, 0, h_adler},
  {0xad3ca0u, 0, h_unfilter}, {0xa863f0u, 0, h_alpha}, {0xab1e80u, 0, h_crc}, {0xadc670u, 0, h_bitrev}, {0xb116e0u, 0, h_to_i32}, {0xb11760u, 0, h_to_i64},
  {0xa84d94u, 0xa84dd6u, h_pic_rows}, {0xa84e4fu, 0xa84e6eu, h_pic_alpha}, {0xa84e6eu, 0, h_pic_keep}, {0xa84f4du, 0xa84f52u, h_pic_end},
};
#define NHOOKS (sizeof HOOKS / sizeof *HOOKS)
static uint32_t jit_hook(CpuState *s, uint32_t va) {
  for (unsigned i = 0; i < NHOOKS; ++i) if (HOOKS[i].va == va) return (uint32_t)HOOKS[i].f(s);
  return 0;
}

/* ---- instructions the translator leaves to the port -------------- */
uint32_t recomp_other_cpuid(CpuState *s, uint32_t leaf);
static void where_say(const char *t) { fprintf(stderr, "[where]%s\n", t); }
static uint32_t jit_trap(CpuState *s, uint32_t va) {
  const uint8_t *p = (const uint8_t *)isaac_g(va);
  if (p[0] == 0x0fu && p[1] == 0xa2u) {                                    /* cpuid: no AVX, no MMX */
    uint32_t r = recomp_other_cpuid(s, s->EAX);
    s->EAX = R32(r); s->EBX = R32(r + 4u); s->EDX = R32(r + 8u); s->ECX = R32(r + 12u);
    return 1;
  }
  if (p[0] == 0x8cu) return 1;                                             /* mov m16, sreg: only for the crash report of the C runtime */
  if (p[0] == 0x9cu) { s->ESP -= 4u; R32(s->ESP) = s->eflags | 2u; return 1; }   /* pushfd, popfd: is there a cpuid? */
  if (p[0] == 0x9du) { s->eflags = R32(s->ESP); s->ESP += 4u; return 1; }
  fprintf(stderr, "[jit] instruction not translated at %08x: %02x %02x %02x %02x %02x %02x (esp %08x, returns to %08x)\n",
          va, p[0], p[1], p[2], p[3], p[4], p[5], s->ESP, R32(s->ESP));
  /* mov m16, ss: only the runtime's report of a stack written past its place has it; EBP is that report's and what called it is above */
  if (p[0] == 0x66u && p[1] == 0x8cu) { fprintf(stderr, "[jit] the game found its stack written over:\n"); duo_where((const uint32_t *)isaac_g(s->EBP), 3072, s->EBP, (const uint8_t *)isaac_g(G_TEXT_LO), G_TEXT_LO, G_TEXT_HI, where_say); }
  abort();
}

/* ---- the table --------------------------------------------------- */
static void jit_add(uint32_t va, const uint8_t *code) { g_fn[va - G_TEXT_LO] = (guest_fn)(uintptr_t)code; ++g_count; }
static void jit_new_slot(uint32_t n, uint32_t va);
static guest_fn jit_get(uint32_t va) {
  uint32_t off = va - G_TEXT_LO;
  if (off >= G_TEXT_HI - G_TEXT_LO) return NULL;
  if (g_fn[off]) return g_fn[off];
  double t = now_ms();
  const uint8_t *code = td_one(va, jit_new_slot);
  if (!code) { char w[160]; td_why(w, sizeof w); fprintf(stderr, "[jit] %08x cannot be translated: %s\n", va, w); return NULL; }
  jit_add(va, code); ++g_late;
  for (uint32_t i = 0; i < g_slots; ++i) if (g_slot_va[i] == va) { g_slot[i] = g_fn[off]; break; }
  t = now_ms() - t;
  if (t > 8.0 || g_late <= 40u) fprintf(stderr, "[jit] %08x translated now, %.1f ms (number %u)\n", va, t, g_late);
  return g_fn[off];
}
static void jit_call(CpuState *s, uint32_t va) {
  uint32_t off = va - G_TEXT_LO;
  ++g_calls;
  if (off < G_TEXT_HI - G_TEXT_LO) { guest_fn f = g_fn[off] ? g_fn[off] : jit_get(va); if (f) { f(s, va); return; } }
  recomp_call_indirect(s, va);
  if (recomp_jmp_pending) recomp_run_pending(s);
}
static void jit_new_slot(uint32_t n, uint32_t va) { guest_fn f = g_fn[va - G_TEXT_LO]; g_slot[n] = f ? f : (guest_fn)jit_call; g_slot_va[n] = va; if (n >= g_slots) g_slots = n + 1; }

/* The program is translated the first time (or when the app or the game change) and kept in `cache`. */
static char g_segs[4096], g_cache[4096];
static uint8_t *g_blob; static size_t g_blob_len;
void jit_files(const char *segs, const char *cache) { snprintf(g_segs, sizeof g_segs, "%s", segs); snprintf(g_cache, sizeof g_cache, "%s", cache); }
static int jit_init(void) {
  if (g_blob) return 1;
  FILE *f = fopen(g_segs, "rb"); if (!f) return 0;
  fseek(f, 0, SEEK_END); g_blob_len = (size_t)ftell(f); rewind(f); uint8_t *b = malloc(g_blob_len);
  if (!b || fread(b, 1, g_blob_len, f) != g_blob_len) { fclose(f); free(b); return 0; }
  fclose(f);
  uint32_t h[2 * NHOOKS]; for (unsigned i = 0; i < NHOOKS; ++i) { h[2 * i] = HOOKS[i].va; h[2 * i + 1] = HOOKS[i].to; }
  td_init(b, g_blob_len, h, NHOOKS); g_blob = b;
  return 1;
}
/* -1: it could not; otherwise it is there. Asked from the app, with its progress on the screen, or when the game starts. */
int jit_make(int threads) { return jit_init() ? td_make(g_cache, (uint32_t)threads) : -1; }
uint32_t jit_total(void) { return td_total(); }
uint32_t jit_progress(void) { return td_progress(); }

static void jit_start(void) {
  if (g_fn) return;
  double t = now_ms();
  if (jit_make(4) < 0) { fprintf(stderr, "[jit] the game could not be translated (%s, %s)\n", g_segs, g_cache); abort(); }
  double t1 = now_ms();
  g_fn = mmap(NULL, (size_t)(G_TEXT_HI - G_TEXT_LO) * sizeof *g_fn, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
  g_slot_va = calloc(65536, 4);
  if (g_fn == MAP_FAILED || !g_slot_va) abort();
  const uint64_t syms[6] = {(uint64_t)(uintptr_t)recomp_mem_base, (uint64_t)(uintptr_t)g_slot, (uint64_t)(uintptr_t)jit_call,
                            (uint64_t)(uintptr_t)jit_call, (uint64_t)(uintptr_t)jit_hook, (uint64_t)(uintptr_t)jit_trap};
  if (td_load(g_cache, syms, jit_add, jit_new_slot) < 0) { fprintf(stderr, "[jit] the translation could not be loaded\n"); abort(); }
  for (uint32_t i = 0; i < g_slots; ++i) { guest_fn f = g_fn[g_slot_va[i] - G_TEXT_LO]; if (f) g_slot[i] = f; }
  fprintf(stderr, "[jit] %u functions and %u slots ready: translating %.0f ms, loading %.0f ms\n", g_count, g_slots, t1 - t, now_ms() - t1);
}

/* ---- the port's side ---------------------------------------------- */
int isaac_lifted_dispatch_cached(uint32_t va, CpuState *restrict cpu) {
  uint32_t off = va - G_TEXT_LO;
  if (off >= G_TEXT_HI - G_TEXT_LO || !g_fn || !g_fn[off]) return 0;
  ++g_calls; g_fn[off](cpu, va);
  return 1;
}
int isaac_lifted_dispatch(uint32_t va, CpuState *restrict cpu) {
  if (!g_fn) jit_start();
  guest_fn f = jit_get(va);
  if (!f) return 0;
  ++g_calls; f(cpu, va);
  return 1;
}
int isaac_dispatch_return(uint32_t va, CpuState *restrict cpu) { return isaac_lifted_dispatch(va, cpu); }   /* any address will do */
uint32_t isaac_dispatch_calls(void) { return g_calls; }
void isaac_dispatch_report(void) { fprintf(stderr, "[jit] %u functions, %u of them translated while playing, %u calls through the table\n", g_count, g_late, g_calls); }

/* setjmp/longjmp of the game (and C++ exceptions, which host_shims_eh.c carries out): the native frames are dropped and
 * the game goes on from the address in EIP, function by function, until it leaves the program (a return address of 0). */
/* _setjmp and not setjmp: on Android that one keeps the signals too, two calls to the system each time a mod asks the game something. */
static jmp_buf g_guest_jmp;
uint32_t g_guest_call_esp = 0xFFFFFFFFu;
void isaac_guest_longjmp(CpuState *restrict cpu) { (void)cpu; _longjmp(g_guest_jmp, 1); }
void isaac_guest_jmp_save(void *dst) { memcpy(dst, g_guest_jmp, sizeof(jmp_buf)); }
void isaac_guest_jmp_restore(const void *src) { memcpy(g_guest_jmp, src, sizeof(jmp_buf)); }
unsigned isaac_guest_jmp_size(void) { return (unsigned)sizeof(jmp_buf); }
static __attribute__((noinline)) void guest_call(uint32_t va, CpuState *restrict cpu) {
  recomp_last_cpu = (struct CpuState *)cpu;
  if (_setjmp(g_guest_jmp) == 0) {
    if (isaac_lifted_dispatch(va, cpu)) { if (recomp_jmp_pending) recomp_run_pending(cpu); return; }
    fprintf(stderr, "[jit] call to %08x, which is not in the program\n", va);
    abort();
  }
  for (;;) {
    if (recomp_jmp_pending) recomp_run_pending(cpu);
    if (cpu->EIP < G_TEXT_LO || cpu->EIP >= G_TEXT_HI || !isaac_lifted_dispatch(cpu->EIP, cpu)) return;
  }
}
void isaac_guest_call(uint32_t va, CpuState *restrict cpu) {
  jmp_buf saved; uint32_t esp = g_guest_call_esp;
  memcpy(saved, g_guest_jmp, sizeof(jmp_buf));
  g_guest_call_esp = cpu->ESP;
  guest_call(va, cpu);
  memcpy(g_guest_jmp, saved, sizeof(jmp_buf));
  g_guest_call_esp = esp;
}
