/* TboiDroid Duo, Copyright (C) 2026 espi0207 <https://github.com/espi0207/tboidroid-duo>
 * SPDX-License-Identifier: GPL-3.0-only */
/* duo_mods.h: which mods are on, told apart by what is in them, and what one player has to change to play with another. */
#include "duo_mods.h"
#include <stdio.h>
#include <sys/stat.h>
static int wrong, n;
static void is(const char *what, long got, long want) { ++n; if (got != want) { ++wrong; printf("FAIL %s: %ld, not %ld\n", what, got, want); } }
static char D[600];
static void put(const char *rel, const char *words) {
  char p[1200]; snprintf(p, sizeof p, "%s/%s", D, rel); for (char *c = p + strlen(D) + 1; *c; ++c) if (*c == '/') { *c = 0; mkdir(p, 0755); *c = '/'; }
  FILE *f = fopen(p, "wb"); if (!f) { is("the test can write", 0, 1); return; } fputs(words, f); fclose(f);
}
static void meta(const char *mod, const char *name, const char *ver, const char *more) { char p[300], w[600]; snprintf(p, sizeof p, "%s/metadata.xml", mod); snprintf(w, sizeof w, "<metadata>\n <name>%s</name>\n <version> %s </version>%s</metadata>", name, ver, more); put(p, w); }
static mod_one one(const char *mod) { char p[900]; mod_one m; snprintf(p, sizeof p, "%s/%s", D, mod); is("it can be read", mod_read(p, &m) != 0, 1); return m; }
static int same(mod_one a, mod_one b) { return !memcmp(a.hash, b.hash, sizeof a.hash); }
static mod_one made(const char *name, const char *ver, int h) { mod_one m = {0}; snprintf(m.name, sizeof m.name, "%s", name); snprintf(m.version, sizeof m.version, "%s", ver); memset(m.hash, h, sizeof m.hash); return m; }
static int why(const mod_diff *d, int nd, const char *name) { for (int i = 0; i < nd; ++i) if (!strcmp(d[i].name, name)) return d[i].what; return -1; }

int main(int argc, char **argv) {
  snprintf(D, sizeof D, "%s", argc > 1 ? argv[1] : "."); mod_one a, b;

  /* what is in a mod */
  meta("a", "Mei &amp; Co", "1.93", ""); put("a/main.lua", "print(1)"); put("a/resources/gfx/x.png", "png"); put("a/content/items.xml", "<items/>");
  a = one("a"); is("its name", strcmp(a.name, "Mei & Co"), 0); is("its version", strcmp(a.version, "1.93"), 0);
  meta("b", "Mei &amp; Co", "1.93", "<id>77</id>"); put("b/content/items.xml", "<items/>"); put("b/resources/gfx/x.png", "png"); put("b/main.lua", "print(1)"); put("b/thumbnail.png", "other");
  put("b/save1.dat", "mine"); put("b/disable.it", "");
  b = one("b"); is("the same mod from another place", same(a, b), 1);
  put("b/main.lua", "print(2)"); is("one letter of its code", same(a, one("b")), 0); put("b/main.lua", "print(1)"); is("  and back", same(a, one("b")), 1);
  put("b/resources/gfx/y.png", "png"); is("one more file", same(a, one("b")), 0);
  put("c/main.lua", "print(1)"); put("c/resources/gfx/z.png", "png"); put("c/content/items.xml", "<items/>"); meta("c", "Mei &amp; Co", "1.93", ""); is("a file with another name", same(a, one("c")), 0);
  put("d/main.lua", ""); is("no metadata: its folder is its name", strcmp(one("d").name, "d"), 0);
  meta("e", "", "", ""); is("an empty name: its folder", strcmp(one("e").name, "e"), 0);
  { char big[900]; memset(big, 'x', sizeof big); big[sizeof big - 1] = 0; char w[1200]; snprintf(w, sizeof w, "<metadata><name>%.400s</name><version>1</version>", big); put("f/metadata.xml", w); is("a very long name fits", strlen(one("f").name) < sizeof a.name, 1); }
  { char p[700]; snprintf(p, sizeof p, "%s/none", D); is("a folder that is not there", mod_read(p, &b), 0); }

  { char p[700]; put("g/save2.dat", "x"); put("g/metadata.xml", "<name>G</name>"); snprintf(p, sizeof p, "%s/g", D); is("only what does not count", mod_read(p, &b), 2); }

  /* two players */
  mod_one H[4] = {made("A", "1.0", 1), made("B", "2.0", 2), made("C", "1.0", 3)}, G[4]; mod_diff d[MODS_MOST * 2]; int nd;
  G[0] = H[2]; G[1] = H[0]; G[2] = H[1]; is("the same in another order", mods_compare(H, 3, G, 3, d, MODS_MOST * 2), 0);
  G[2] = made("B", "1.9", 9); nd = mods_compare(H, 3, G, 3, d, MODS_MOST * 2); is("another version", nd, 1); is("  said so", why(d, nd, "B"), MOD_VERSION); is("  the room's", strcmp(d[0].room, "2.0"), 0); is("  mine", strcmp(d[0].mine, "1.9"), 0);
  G[2] = made("B", "2.0", 9); nd = mods_compare(H, 3, G, 3, d, MODS_MOST * 2); is("the same version, but not the same", why(d, nd, "B"), MOD_CONTENT);
  nd = mods_compare(H, 3, G, 2, d, MODS_MOST * 2); is("one is missing", nd == 1 && why(d, nd, "B") == MOD_MISSING, 1);
  G[2] = H[1]; G[3] = made("Z", "1", 5); nd = mods_compare(H, 3, G, 4, d, MODS_MOST * 2); is("one too many", nd == 1 && why(d, nd, "Z") == MOD_EXTRA, 1);
  nd = mods_compare(H, 3, NULL, 0, d, MODS_MOST * 2); is("none at all", nd, 3); is("  no more than there is room for", mods_compare(H, 3, NULL, 0, d, 2), 2);
  { u8 x[MOD_HASH], y[MOD_HASH]; G[0] = H[2]; G[1] = H[0]; G[2] = H[1]; mods_sum(H, 3, x); mods_sum(G, 3, y); is("one number for all, whatever the order", memcmp(x, y, sizeof x), 0); G[1].hash[3] ^= 1; mods_sum(G, 3, y); is("  and another for others", !!memcmp(x, y, sizeof x), 1);
    G[1] = H[0]; snprintf(G[1].name, sizeof G[1].name, "!A"); mods_sum(G, 3, y); is("  a name that leaves them in the same order, the same", memcmp(x, y, sizeof x), 0); is("    and nothing to say", mods_compare(H, 3, G, 3, d, MODS_MOST * 2), 0);
    snprintf(G[1].name, sizeof G[1].name, "ZZ A"); mods_sum(G, 3, y); is("  the game loads them by name: in another order, another number", !!memcmp(x, y, sizeof x), 1);
    nd = mods_compare(H, 3, G, 3, d, MODS_MOST * 2); is("    and which one it is", nd == 1 && d[0].what == MOD_ORDER && !strcmp(d[0].name, "A") && !strcmp(d[0].room, "A") && !strcmp(d[0].mine, "ZZ A"), 1);
    mods_sum(NULL, 0, x); int z = 0; for (int i = 0; i < MOD_HASH; ++i) z |= x[i]; is("  none is zeros", z, 0); }

  /* in pieces, over the network, from somebody who may be anybody */
  { static mod_one many[MODS_MOST], back[MODS_MOST]; int got = 0; u8 p[1200]; mods_in in = {0}; for (int i = 0; i < MODS_MOST; ++i) { char q[60]; snprintf(q, sizeof q, "A mod with quite a long name, number %d", i); many[i] = made(q, "1.2.3", i); }
    int parts = 0, most = 0; for (int from = 0; from < MODS_MOST; ) { int next; size_t len = mods_pack(many, MODS_MOST, from, p, sizeof p, &next); if (!len || next <= from) { is("it goes on", 0, 1); break; } if ((int)len > most) most = (int)len; ++parts; got = mods_unpack(&in, p, len); from = next; }
    is("all of them arrive", got == 1 && in.n == MODS_MOST, 1); is("  as they were", in.n == MODS_MOST && !memcmp(in.m, many, sizeof many), 1); is("  in packets that fit", most <= 1200 && parts > 1, 1);
    mods_in two = {0}; int nx; size_t l1 = mods_pack(many, 40, 0, p, sizeof p, &nx); is("half of it is not all", mods_unpack(&two, p, l1), 0); is("  the same half again changes nothing", mods_unpack(&two, p, l1) == 0 && two.have == nx, 1);
    is("an empty list is a list", ({ mods_in z = {0}; size_t l = mods_pack(NULL, 0, 0, p, sizeof p, &nx); mods_unpack(&z, p, l) == 1 && z.n == 0; }), 1);
    unsigned r = 1; for (int i = 0; i < 200000; ++i) { mods_in j = {0}; size_t l = mods_pack(many, 30, i % 30, p, sizeof p, &nx); for (int k = 0; k < 1 + i % 5; ++k) { r = r * 1103515245u + 12345u; p[(r >> 8) % l] = (u8)(r >> 20); } if (i % 3 == 0) l = (r >> 5) % (l + 1); mods_unpack(&j, p, l); for (int k = 0; k < j.n && k < MODS_MOST; ++k) if (memchr(j.m[k].name, 0, sizeof j.m[k].name) == NULL || memchr(j.m[k].version, 0, sizeof j.m[k].version) == NULL) ++wrong; }
    for (int k = 0; k < 256; ++k) { u8 c[8] = {(u8)k, 255, 0, 255, 1, 2, 3, 4}; mods_in j = {0}; mods_unpack(&j, c, (size_t)(k % 9)); } is("nothing broken by nonsense", 1, 1);
    memcpy(back, in.m, sizeof back); (void)back; }
  { mod_one x = made("a\nb\x01<c>", "1\t", 1); u8 p[1200]; int nx; mods_in in = {0}; size_t l = mods_pack(&x, 1, 0, p, sizeof p, &nx); mods_unpack(&in, p, l); is("no odd letters in what will be shown", strcspn(in.m[0].name, "\n\x01") == strlen(in.m[0].name) && strcspn(in.m[0].version, "\t") == strlen(in.m[0].version), 1); }
  { char t[MOD_NAME]; mod_words(t, sizeof t, "Pok\xc3\xa9mon \xe4\xb8\xad", 99); is("letters of other languages stay", strcmp(t, "Pok\xc3\xa9mon \xe4\xb8\xad"), 0);
    mod_words(t, sizeof t, "a\xff\xc3(b\xed\xa0\x80" "c\xc0\x80", 99); is("what is no letter does not", strcmp(t, "a?" "?(b???c?" "?"), 0);
    mod_words(t, sizeof t, "x\xf0\x9f\x98\x80y", 99); is("nor what Java would choke on", strcmp(t, "x?y"), 0);
    mod_words(t, sizeof t, "a\xe2\x80\xae" "b\xe2\x81\xa6" "c\xe2\x80\x8f" "d\xd8\x9c" "e\xe2\x80\xa8" "f", 99); is("nor what turns the line around or breaks it", strcmp(t, "a?b?c?d?e?f"), 0);
    char u[6]; mod_words(u, sizeof u, "abcd\xc3\xa9", 99); is("never half a letter", strcmp(u, "abcd"), 0); mod_words(u, sizeof u, "ab\xc3\xa9", 3); is("  nor at the end of what came", strcmp(u, "ab?"), 0); }
  { static mod_one x[MODS_MOST]; for (int i = 0; i < MODS_MOST; ++i) x[i] = made("same name", "1", i); static mod_diff e[MODS_MOST * 2]; is("many with one name", mods_compare(x, MODS_MOST, x, MODS_MOST, e, MODS_MOST * 2), 0); is("  against others with it", mods_compare(x, 100, x + 100, 100, e, MODS_MOST * 2), 100); }
  { char p[700]; meta("all/b", "Bee", "1", ""); put("all/b/main.lua", "b"); meta("all/a", "Ay", "1", ""); put("all/a/main.lua", "a"); meta("all/off", "Off", "1", ""); put("all/off/disable.it", ""); put("all/loose.txt", "x"); snprintf(p, sizeof p, "%s/all", D); static mod_one l[MODS_MOST]; is("the ones that are on", mods_read(p, l, MODS_MOST, NULL), 2); is("  and no more than fit is said", mods_read(p, l, 1, NULL), -1);
    is("a folder with none", mods_read("/nowhere", l, MODS_MOST, NULL), 0); }
  printf("duo_mods_test: %s, %d checks\n", wrong ? "FAILED" : "ok", n); return wrong != 0;
}
