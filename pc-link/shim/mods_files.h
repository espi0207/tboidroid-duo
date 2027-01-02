/* TboiDroid Duo, Copyright (C) 2026 espi0207 <https://github.com/espi0207/tboidroid-duo>
 * SPDX-License-Identifier: GPL-3.0-only */
/* duo_mods.h reads the mods' files: on Windows, with their names in UTF-8, as they are on Android. A mod's sum has them in it. */
/* Before anything else in every file: Windows has a tell() too, and duo_net.c one of its own. */
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <windows.h>
#define tell tell_of_windows
#include <io.h>
#undef tell
#include <dirent.h>
#include <stdio.h>
#include <sys/stat.h>
#include <stdlib.h>
#include <wchar.h>
#ifdef LINK_MODS_FILES
static wchar_t *mf_w(const char *s, wchar_t *w, int n) { return MultiByteToWideChar(CP_UTF8, 0, s, -1, w, n) > 0 ? w : NULL; }
typedef struct { _WDIR *d; struct { char d_name[1024]; } e; } mf_dir;
static mf_dir *mf_opendir(const char *p) { wchar_t w[1100]; _WDIR *d = mf_w(p, w, 1100) ? _wopendir(w) : NULL; if (!d) return NULL; mf_dir *m = calloc(1, sizeof *m); if (m) m->d = d; else _wclosedir(d); return m; }
static void *mf_readdir(mf_dir *m) { struct _wdirent *e = _wreaddir(m->d); if (!e) return NULL; if (!WideCharToMultiByte(CP_UTF8, 0, e->d_name, -1, m->e.d_name, sizeof m->e.d_name, NULL, NULL)) m->e.d_name[0] = '?', m->e.d_name[1] = 0; return &m->e; }
static int mf_closedir(mf_dir *m) { _wclosedir(m->d); free(m); return 0; }
struct mf_stat { int st_mode; };
static int mf_stat_(const char *p, struct mf_stat *s) { wchar_t w[1100]; struct _stat64 t; if (!mf_w(p, w, 1100) || _wstat64(w, &t)) return -1; s->st_mode = t.st_mode; return 0; }
static FILE *mf_fopen(const char *p, const char *m) { wchar_t w[1100], k[8]; return mf_w(p, w, 1100) && mf_w(m, k, 8) ? _wfopen(w, k) : NULL; }
#define DIR mf_dir
#define opendir mf_opendir
#define dirent mf_dirent
struct mf_dirent { char d_name[1024]; };
#define readdir mf_readdir
#define closedir mf_closedir
#define stat mf_stat
#define fopen mf_fopen
#define mf_stat(p, s) mf_stat_(p, s)
#endif
