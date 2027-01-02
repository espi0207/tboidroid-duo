/* TboiDroid Duo, Copyright (C) 2026 espi0207 <https://github.com/espi0207/tboidroid-duo>
 * SPDX-License-Identifier: GPL-3.0-only */
#pragma once
/* The mods of two players who want to play together: which ones are on, and what one has to change to have the same as the
 * other. A mod is known by what is in its files, not by what it says of itself. Only names, versions and hashes ever leave the
 * device: never a file of a mod. What comes from the other side is not to be trusted, and ends on the screen. */
#include <dirent.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "monocypher/monocypher.h"
typedef uint8_t u8;
enum { MOD_NAME = 72, MOD_VER = 20, MOD_HASH = 16, MODS_MOST = 200 };
typedef struct { char name[MOD_NAME], version[MOD_VER]; u8 hash[MOD_HASH]; } mod_one;

/* Text for the screen: at most len bytes of s, whole letters only, and ? for what is none, what Java's strings do not take
 * (four bytes) and what turns a line around or breaks it. */
static void mod_words(char *out, size_t cap, const char *s, size_t len) {
  size_t o = 0; const u8 *p = (const u8 *)s; size_t i = 0;
  while (i < len && p[i]) {
    size_t n = p[i] < 0x80 ? 1 : p[i] >= 0xc2 && p[i] < 0xe0 ? 2 : p[i] >= 0xe0 && p[i] < 0xf0 ? 3 : p[i] >= 0xf0 && p[i] < 0xf5 ? 4 : 0; int ok = n > 0;
    for (size_t k = 1; k < n && ok; ++k) ok = i + k < len && (p[i + k] & 0xc0) == 0x80;
    uint32_t c = !ok ? 0 : n == 1 ? p[i] : n == 2 ? (p[i] & 31u) << 6 | (p[i + 1] & 63u) : n == 3 ? (p[i] & 15u) << 12 | (p[i + 1] & 63u) << 6 | (p[i + 2] & 63u) : 0;
    if (!ok) n = 1;
    if (c < 32 || c == 127 || (c >= 0x80 && c < 0xa0) || (n == 3 && c < 0x800) || (c >= 0xd800 && c < 0xe000) || c == 0x61c || (c >= 0x200b && c <= 0x200f) || (c >= 0x2028 && c <= 0x202e) || (c >= 0x2060 && c <= 0x206f) || c == 0xfeff || c >= 0xfff0) {
      if (n == 3 && ok && (c < 0x800 || (c >= 0xd800 && c < 0xe000))) n = 1;       /* no letter at all: byte by byte */
      if (o + 1 >= cap) break;
      out[o++] = '?';
    } else { if (o + n >= cap) break; memcpy(out + o, p + i, n); o += n; }
    i += n;
  }
  if (cap) out[o] = 0;
}

/* ---- what is in a mod ---------------------------------------------- */
typedef struct { char *path; u8 hash[32]; } mod_file;
typedef struct { mod_file *f; int n, cap, bad; } mod_files;
static int mod_order(const void *a, const void *b) { return strcmp(((const mod_file *)a)->path, ((const mod_file *)b)->path); }
static int mod_hash_file(const char *path, u8 out[32]) {
  FILE *f = fopen(path, "rb"); if (!f) return 0;
  crypto_blake2b_ctx c; crypto_blake2b_init(&c, 32); static _Thread_local u8 b[65536]; size_t n;
  while ((n = fread(b, 1, sizeof b, f)) > 0) crypto_blake2b_update(&c, b, n);
  int ok = !ferror(f); fclose(f); crypto_blake2b_final(&c, out); return ok;
}
/* rel: where in the mod, "" at its door. What does not change how it plays, or is each player's own, does not count. */
static void mod_walk(const char *top, const char *rel, int deep, mod_files *all) {
  char p[1024]; if (deep > 16 || snprintf(p, sizeof p, "%s%s%s", top, *rel ? "/" : "", rel) >= (int)sizeof p) { all->bad = 1; return; }
  DIR *d = opendir(p); if (!d) { all->bad = 1; return; }
  for (struct dirent *e; !all->bad && (e = readdir(d)); ) {
    const char *q = e->d_name; size_t l = strlen(q); if (*q == '.') continue;
    if (!*rel && (!strcmp(q, "metadata.xml") || !strcmp(q, "thumbnail.png") || !strcmp(q, "disable.it") || (!strncmp(q, "save", 4) && l > 4 && !strcmp(q + l - 4, ".dat")))) continue;
    char r[1024], w[1024]; struct stat st;
    if (snprintf(r, sizeof r, "%s%s%s", rel, *rel ? "/" : "", q) >= (int)sizeof r || snprintf(w, sizeof w, "%s/%s", top, r) >= (int)sizeof w || stat(w, &st)) { all->bad = 1; break; }
    if (S_ISDIR(st.st_mode)) { mod_walk(top, r, deep + 1, all); continue; }
    if (!S_ISREG(st.st_mode)) continue;
    if (all->n == all->cap) { int cap = all->cap ? all->cap * 2 : 64; mod_file *m = cap > 1 << 17 ? NULL : (mod_file *)realloc(all->f, (size_t)cap * sizeof *m); if (!m) { all->bad = 1; break; } all->f = m; all->cap = cap; }
    mod_file *f = &all->f[all->n]; if (!(f->path = strdup(r))) { all->bad = 1; break; }
    ++all->n; for (char *c = f->path; *c; ++c) if (*c >= 'A' && *c <= 'Z') *c += 32;
    if (!mod_hash_file(w, f->hash)) all->bad = 1;
  }
  closedir(d);
}
static void mod_tag(const char *xml, const char *tag, char *out, size_t cap) {
  char a[24], b[24]; snprintf(a, sizeof a, "<%s>", tag); snprintf(b, sizeof b, "</%s>", tag); out[0] = 0;
  const char *s = strstr(xml, a), *e = s ? strstr(s, b) : NULL; if (!e) return;
  s += strlen(a); while (s < e && (u8)*s <= 32) ++s;
  while (e > s && (u8)e[-1] <= 32) --e;
  char t[512]; size_t n = 0;
  static const struct { const char *from; char to; } X[] = {{"&amp;", '&'}, {"&lt;", '<'}, {"&gt;", '>'}, {"&quot;", '"'}, {"&apos;", '\''}};
  while (s < e && n < sizeof t - 1) { size_t k = 0; if (*s == '&') while (k < 5 && strncmp(s, X[k].from, strlen(X[k].from))) ++k; else k = 5; if (k < 5) { t[n++] = X[k].to; s += strlen(X[k].from); } else t[n++] = *s++; }
  mod_words(out, cap, t, n);
}
/* The mod in a folder. 0: it could not all be read, and then nothing can be said of it. 2: there is nothing in it. */
static int mod_read(const char *folder, mod_one *m) {
  memset(m, 0, sizeof *m); struct stat st; if (stat(folder, &st) || !S_ISDIR(st.st_mode)) return 0;
  char p[1024]; static _Thread_local char x[16384]; size_t n = 0; if (snprintf(p, sizeof p, "%s/metadata.xml", folder) >= (int)sizeof p) return 0;
  FILE *f = fopen(p, "rb"); if (f) { n = fread(x, 1, sizeof x - 1, f); fclose(f); } x[n] = 0;
  mod_tag(x, "name", m->name, sizeof m->name); mod_tag(x, "version", m->version, sizeof m->version);
  if (!m->name[0]) { const char *b = strrchr(folder, '/'); b = b ? b + 1 : folder; mod_words(m->name, sizeof m->name, b, strlen(b)); }
  mod_files all = {0}; mod_walk(folder, "", 0, &all);
  if (!all.bad) {
    if (all.n) qsort(all.f, (size_t)all.n, sizeof *all.f, mod_order);
    crypto_blake2b_ctx c; crypto_blake2b_init(&c, MOD_HASH);
    for (int i = 0; i < all.n; ++i) { crypto_blake2b_update(&c, (const u8 *)all.f[i].path, strlen(all.f[i].path) + 1); crypto_blake2b_update(&c, all.f[i].hash, 32); }
    crypto_blake2b_final(&c, m->hash);
  }
  for (int i = 0; i < all.n; ++i) free(all.f[i].path);
  free(all.f); return all.bad ? 0 : all.n ? 1 : 2;
}
/* Those that are on, in the folder of them all: how many, or -1 (more than cap, or one that cannot be read).
 * on: whether a folder's mod is on, where that is kept somewhere else too; NULL: its disable.it says it. */
static int mods_read(const char *folder, mod_one *m, int cap, int (*on)(const char *)) {
  DIR *d = opendir(folder); if (!d) return 0;
  int n = 0;
  for (struct dirent *e; n >= 0 && (e = readdir(d)); ) {
    char p[900], q[920]; struct stat st; if (e->d_name[0] == '.') continue;
    if (snprintf(p, sizeof p, "%s/%s", folder, e->d_name) >= (int)sizeof p) { n = -1; break; }
    if (stat(p, &st) || !S_ISDIR(st.st_mode)) continue;
    snprintf(q, sizeof q, "%s/disable.it", p); if (on ? !on(e->d_name) : !stat(q, &st)) continue;
    if (n == cap) { n = -1; break; }
    int is = mod_read(p, &m[n]); if (!is) n = -1; else if (is == 1) ++n;
  }
  closedir(d); return n;
}

/* ---- two players --------------------------------------------------- */
static int mods_by_hash(const void *a, const void *b) { return memcmp(((const mod_one *)a)->hash, ((const mod_one *)b)->hash, MOD_HASH); }
/* As the game loads them: by the name in their metadata, which is not in the hash. Who changes it, to have one before another, plays another game. */
static int mods_by_name(const void *a, const void *b) { int k = strcmp(((const mod_one *)a)->name, ((const mod_one *)b)->name); return k ? k : mods_by_hash(a, b); }
/* One number for a whole list, in whatever order it is given. All zeros: no mods. */
static void mods_sum(const mod_one *m, int n, u8 out[MOD_HASH]) {
  memset(out, 0, MOD_HASH); if (n <= 0) return;
  mod_one *s = (mod_one *)malloc((size_t)n * sizeof *s); if (!s) { memset(out, 0xff, MOD_HASH); return; }
  memcpy(s, m, (size_t)n * sizeof *s); qsort(s, (size_t)n, sizeof *s, mods_by_name);
  crypto_blake2b_ctx c; crypto_blake2b_init(&c, MOD_HASH); for (int i = 0; i < n; ++i) crypto_blake2b_update(&c, s[i].hash, MOD_HASH);
  crypto_blake2b_final(&c, out); free(s);
}
enum { MOD_MISSING, MOD_EXTRA, MOD_VERSION, MOD_CONTENT, MOD_ORDER };
typedef struct { int what; char name[MOD_NAME], room[MOD_NAME], mine[MOD_NAME]; } mod_diff;    /* the versions, of the room and mine; the names, if it is the order */
static int mods_compare(const mod_one *room, int nr, const mod_one *mine, int nm, mod_diff *d, int cap) {
  u8 r[MODS_MOST] = {0}, m[MODS_MOST] = {0}; int n = 0; if (nr > MODS_MOST) nr = MODS_MOST; if (nm > MODS_MOST) nm = MODS_MOST;
  for (int i = 0; i < nr; ++i) for (int k = 0; k < nm; ++k) if (!m[k] && !memcmp(room[i].hash, mine[k].hash, MOD_HASH)) { r[i] = m[k] = 1; break; }
  for (int i = 0; i < nr && n < cap; ++i) if (!r[i]) {
    int k = 0; while (k < nm && (m[k] || strcmp(room[i].name, mine[k].name))) ++k;
    mod_diff *x = &d[n++]; memset(x, 0, sizeof *x); snprintf(x->name, sizeof x->name, "%s", room[i].name); snprintf(x->room, sizeof x->room, "%s", room[i].version);
    if (k == nm) { x->what = MOD_MISSING; continue; }
    m[k] = 1; snprintf(x->mine, sizeof x->mine, "%s", mine[k].version); x->what = strcmp(x->room, x->mine) ? MOD_VERSION : MOD_CONTENT;
  }
  for (int k = 0; k < nm && n < cap; ++k) if (!m[k]) { mod_diff *x = &d[n++]; memset(x, 0, sizeof *x); x->what = MOD_EXTRA; snprintf(x->name, sizeof x->name, "%s", mine[k].name); snprintf(x->mine, sizeof x->mine, "%s", mine[k].version); }
  u8 x[MOD_HASH], y[MOD_HASH]; if (n || nr != nm) return n;
  mods_sum(room, nr, x); mods_sum(mine, nm, y); if (!memcmp(x, y, sizeof x)) return 0;
  memset(m, 0, sizeof m);                                   /* the same ones, in another order: those with another name */
  for (int i = 0; i < nr && n < cap; ++i) for (int pass = 0, k = 0; pass < 2; ++k) {      /* first, one with its name, if there are two alike */
    if (k == nm) { k = -1; ++pass; continue; }
    if (m[k] || memcmp(room[i].hash, mine[k].hash, MOD_HASH) || (!pass && strcmp(room[i].name, mine[k].name))) continue;
    m[k] = 1; if (!pass) break;
    mod_diff *z = &d[n++]; memset(z, 0, sizeof *z); z->what = MOD_ORDER; snprintf(z->name, sizeof z->name, "%s", room[i].name); snprintf(z->room, sizeof z->room, "%s", room[i].name); snprintf(z->mine, sizeof z->mine, "%s", mine[k].name); break;
  }
  return n;
}

/* ---- a list, in pieces that fit in a packet ------------------------- */
/* total, first and how many of them (a byte each), and each one: its name and version with their lengths before, and its hash */
static size_t mods_pack(const mod_one *m, int n, int from, u8 *p, size_t cap, int *next) {
  *next = from; if (cap < 3 || n < 0 || n > MODS_MOST || from < 0 || from > n) return 0;
  size_t o = 3; int k = from;
  for (; k < n; ++k) {
    size_t a = strlen(m[k].name), b = strlen(m[k].version); if (o + 2 + a + b + MOD_HASH > cap) break;
    p[o++] = (u8)a; memcpy(p + o, m[k].name, a); o += a; p[o++] = (u8)b; memcpy(p + o, m[k].version, b); o += b; memcpy(p + o, m[k].hash, MOD_HASH); o += MOD_HASH;
  }
  p[0] = (u8)n; p[1] = (u8)from; p[2] = (u8)(k - from); *next = k; return o;
}
typedef struct { mod_one m[MODS_MOST]; int n, have, begun; } mods_in;
/* 1: it is all here. 0: more to come. -1: this is no piece of a list, and it changes nothing. */
static int mods_unpack(mods_in *in, const u8 *p, size_t len) {
  if (len < 3 || p[0] > MODS_MOST || p[1] + p[2] > p[0] || (p[0] && !p[2]) || (in->begun && p[0] != in->n)) return -1;
  size_t o = 3;
  for (int k = 0; k < p[2]; ++k) {                          /* first, that it is what it says */
    if (o >= len || p[o] >= MOD_NAME || o + 1u + p[o] >= len) return -1;
    o += 1u + p[o]; if (p[o] >= MOD_VER || o + 1u + p[o] + MOD_HASH > len) return -1;
    o += 1u + p[o] + MOD_HASH;
  }
  if (o != len) return -1;
  in->begun = 1; in->n = p[0]; if (p[1] != in->have) return in->have == in->n;       /* one that was here already, or came early: it is sent again */
  o = 3;
  for (int k = 0; k < p[2]; ++k) {
    mod_one *m = &in->m[in->have++]; mod_words(m->name, sizeof m->name, (const char *)p + o + 1, p[o]); o += 1u + p[o];
    mod_words(m->version, sizeof m->version, (const char *)p + o + 1, p[o]); o += 1u + p[o]; memcpy(m->hash, p + o, MOD_HASH); o += MOD_HASH;
  }
  return in->have == in->n;
}
