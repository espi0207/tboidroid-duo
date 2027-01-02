/* TboiDroid Duo, Copyright (C) 2026 espi0207 <https://github.com/espi0207/tboidroid-duo>
 * SPDX-License-Identifier: GPL-3.0-only */
/* Two players, two processes, on this machine only: who gets into a room with mods, and what each one is told. */
#include <ifaddrs.h>
#define getifaddrs(l) (-1)                                 /* nothing goes out to the network this is run in */
#include "../duo_net.c"
#include <stdarg.h>
#include <sys/wait.h>
static u8 mem[1 << 20]; static u32 at = 0x1000; static char last_log[2048];
void isaac_log(const char *f, ...) { va_list a; va_start(a, f); vsnprintf(last_log, sizeof last_log, f, a); va_end(a); if (getenv("SEE")) fprintf(stderr, "%d %s\n", getpid(), last_log); }
uint32_t isaac_guest_alloc(uint32_t n) { u32 a = at; at += (n + 15u) & ~15u; return at < sizeof mem ? a : 0; }
void isaac_guest_call(u32 va, CpuState *restrict cpu) { (void)va; (void)cpu; }
uint8_t *recomp_mem_base = mem;
static int wrong; static void is(const char *what, const char *got, const char *want) { const char *m = strstr(got, "more\t"); int lines = 0; for (const char *q = got; *q; ++q) lines += *q == '\n'; if (strchr(want, '*')) { if (!m || strcmp(m, "more\t161\t\t\n") || lines != 42) { ++wrong; printf("FAIL %s: %d lines, [%s]\n", what, lines, m ? m : ""); } return; }
  if (strcmp(got, want)) { ++wrong; printf("FAIL %s:\n  got  [%s]\n  want [%s]\n", what, got, want); } }
static CpuState c; static u32 *a(void) { return (u32 *)(void *)(mem + c.ESP + 4); }
static mod_one made(const char *name, const char *ver, int h) { mod_one m = {0}; snprintf(m.name, sizeof m.name, "%s", name); snprintf(m.version, sizeof m.version, "%s", ver); memset(m.hash, h, sizeof m.hash); return m; }
/* "A1.0#1 B2.0#2": name, version and what is in it */
static int list(const char *s, mod_one *m) { int n = 0, h, k; char name[40], ver[20]; if (!strncmp(s, "many", 4)) { for (n = 0; n < atoi(s + 4); ++n) { char q[60]; snprintf(q, sizeof q, "A mod with quite a long name, number %d", n); m[n] = made(q, "1.0", n + 1); } return n; } while (sscanf(s, " %39[A-Z]%19[0-9.]#%d%n", name, ver, &h, &k) == 3) { m[n++] = made(name, ver, h); s += k; } return n; }
static int entered(void) { int how = 0; while (g_ev_r != g_ev_w) { event *e = &g_ev[g_ev_r++ % 64u]; if (e->id == 504 && e->call) memcpy(&how, e->data + 16, 4); } return how; }
static void sleep_ms(int ms) { struct timespec t = {ms / 1000, ms % 1000 * 1000000L}; nanosleep(&t, NULL); }
static void player_(const char *name, u32 id, const char *mods) {
  static mod_one m[MODS_MOST]; int n = list(mods, m); c.ESP = 0x80000u; g_me = 0x0110000100000000ull | id; snprintf(g_name, sizeof g_name, "%s", name); if (strcmp(mods, "old")) duo_net_mods(m, n);
  const char *v = getenv("NUMBERS"); if (v) duo_net_version((unsigned)atoi(strcmp(name, "Ana") ? strchr(v, ',') + 1 : v));        /* NUMBERS=host,guest: the app's version each one says; the PC says none */
}
static void notes(char *out, size_t cap) { static char b[9000]; size_t o = strlen(out); if (duo_net_mods_said(b, sizeof b)) snprintf(out + o, cap - o, "%s", b); }
/* host: what the one who keeps the room is told. guest: how it went in, and what they are told */
static void two(const char *what, const char *hm, const char *gm, int in, const char *host, const char *guest) {
  int p[2], q[2]; if (pipe(p) || pipe(q)) exit(2);
  fflush(stdout); pid_t k = fork();
  if (!k) {
    static char said[9000]; player_("Ana", 0x2222, hm); a()[0] = 2; a()[1] = 4; match(&c, 13); (void)!write(p[1], "r", 1); fcntl(q[0], F_SETFL, O_NONBLOCK); char x;
    while (read(q[0], &x, 1) != 1) { poll_net(); notes(said, sizeof said); (void)entered(); sleep_ms(4); }
    for (int i = 0; i < 40; ++i) { poll_net(); notes(said, sizeof said); sleep_ms(4); }
    static char all[9100]; snprintf(all, sizeof all, "%d %s", g_room.n, said); (void)!write(p[1], all, strlen(all) + 1); _exit(0);
  }
  char x; static char said[9000], got_[9100], w[9100]; said[0] = got_[0] = 0; (void)!read(p[0], &x, 1); player_("Bea", 0x3333, gm); u64 t = now_ms(); int how = 0;
  while (now_ms() - t < 6000 && !g_nlist) { a()[0] = 0; if (!g_find.call) match(&c, 4); poll_net(); sleep_ms(4); }
  if (!g_nlist) { is(what, "the room is not seen", ""); }
  else { u64 l = g_list[0]; if (!strcmp(gm, "old")) (void)unset(&room_of(l)->data, "duo_mods");      /* one of before does not know what that is */
     a()[0] = (u32)l; a()[1] = (u32)(l >> 32); match(&c, 14); while (now_ms() - t < 16000 && !(how = entered())) { poll_net(); notes(said, sizeof said); sleep_ms(4); } for (int i = 0; i < 20; ++i) { poll_net(); notes(said, sizeof said); sleep_ms(4); } }
  (void)!write(q[1], "x", 1); size_t o = 0; ssize_t r; while (o < sizeof got_ - 1 && (r = read(p[0], got_ + o, sizeof got_ - 1 - o)) > 0) { o += (size_t)r; if (!got_[o - 1]) break; }
  waitpid(k, NULL, 0); char name[200]; snprintf(name, sizeof name, "%s: whether they get in", what); snprintf(w, sizeof w, "%d", how == 1); is(name, w, in ? "1" : "0");
  snprintf(name, sizeof name, "%s: the guest", what); is(name, said, guest); snprintf(name, sizeof name, "%s: the host", what); snprintf(w, sizeof w, "%d %s", in ? 2 : 1, host); is(name, got_, w);
  close(p[0]); close(p[1]); close(q[0]); close(q[1]);
}
/* each case in a process of its own: nothing is left from the one before */
static int one(int i) {
  switch (i) {
  case 0: two("no mods", "", "", 1, "", ""); break;
  case 1: two("the same mods", "A1.0#1 B2.0#2", "B2.0#2 A1.0#1", 1, "", ""); break;
  case 2: two("another version", "A1.0#1 B2.0#2", "A1.0#1 B1.9#3", 0, "host\tBea\nversion\tB\t2.0\t1.9\n", "guest\t\nversion\tB\t2.0\t1.9\n"); break;
  case 3: two("one is missing and one is too many", "A1.0#1 B2.0#2", "A1.0#1 C1#5", 0, "host\tBea\nmissing\tB\t2.0\t\nextra\tC\t\t1\n", "guest\t\nmissing\tB\t2.0\t\nextra\tC\t\t1\n"); break;
  case 4: two("without mods, into a room with them", "A1.0#1", "", 0, "host\tBea\nmissing\tA\t1.0\t\n", "guest\t\nmissing\tA\t1.0\t\n"); break;
  case 5: two("with mods, into a room without", "", "A1.0#1", 0, "", "guest\t\nextra\tA\t\t1.0\n"); break;
  case 6: two("the same version with something else in it", "A1.0#1", "A1.0#2", 0, "host\tBea\ncontent\tA\t1.0\t1.0\n", "guest\t\ncontent\tA\t1.0\t1.0\n"); break;
  case 7: two("as many as there can be, the same", "many200", "many200", 1, "", ""); break;
  case 8: two("a version of before, that knows nothing of this, into a room of now without mods", "", "old", 1, "", ""); break;
  case 9: two("and into one with them", "A1.0#1", "old", 0, "host\tBea\nolder\t\t\t\n", ""); break;
  case 10: two("many, and none the same", "many200", "A1.0#250", 0, "*", "*"); break;
  default: return -1;
  }
  return wrong;
}
int main(void) {
  int bad = 0, n = 0; strcpy(g_dir, "/tmp");
  for (;; ++n) { fflush(stdout); pid_t k = fork(); if (!k) { int r = one(n); fflush(stdout); _exit(r < 0 ? 99 : r); } int st; waitpid(k, &st, 0); if (WIFEXITED(st) && WEXITSTATUS(st) == 99) break; bad += !WIFEXITED(st) || WEXITSTATUS(st); }
  printf("duo_net_mods_test: %s, %d cases\n", bad ? "FAILED" : "ok", n); return bad != 0;
}
