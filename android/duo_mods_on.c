/* TboiDroid Duo, Copyright (C) 2026 espi0207 <https://github.com/espi0207/tboidroid-duo>
 * SPDX-License-Identifier: GPL-3.0-only */
/* Playing together with mods: the ones that are on in this device (duo_mods.h), read while the game starts. */
#include "duo_net.h"
#include <pthread.h>
#include <strings.h>
void isaac_log(const char *f, ...);
static mod_one g_list[MODS_MOST]; static int g_n; static pthread_t g_reader; static enum { NO, READING, GOOD, BAD } g_how;
static char g_mods_dir[900], g_saves[900];
/* As the game will see them (mod_state in native_main.c): what was chosen in its menu, or else a disable.it. The ones that the
 * port brings, and the two that only draw, may be on or not in each device, as before (isaac_duo_only_bundled_mods). */
static int counts(const char *folder) {
  char p[1300]; struct stat st;
  if (!strcasecmp(folder, "external item descriptions_836319872") || !strcasecmp(folder, "enhanced boss bars_2635267643")) return 0;
  snprintf(p, sizeof p, "%s/%s/.isaacduo-version", g_mods_dir, folder); if (!stat(p, &st)) return 0;
  snprintf(p, sizeof p, "%s/mod-state/%s.off", g_saves, folder); if (!stat(p, &st)) return 0;
  snprintf(p, sizeof p, "%s/mod-state/%s.on", g_saves, folder); if (!stat(p, &st)) return 1;
  snprintf(p, sizeof p, "%s/%s/disable.it", g_mods_dir, folder); return stat(p, &st) != 0;
}
static void *reader(void *x) { g_n = mods_read(g_mods_dir, g_list, MODS_MOST, counts); return x; }
/* Before the game starts, with the player's choice. */
void duo_mods_start(int on) {
  const char *m = getenv("ISAAC_NATIVE_MODS_DIR"), *s = getenv("ISAAC_SAVE_DIR"); g_how = NO; if (!on) return;
  snprintf(g_mods_dir, sizeof g_mods_dir, "%s", m && *m ? m : "mods"); snprintf(g_saves, sizeof g_saves, "%s", s && *s ? s : ".");
  g_how = pthread_create(&g_reader, NULL, reader, NULL) ? BAD : READING;
}
/* Has the player asked for it? */
int duo_mods_wanted(void) { return g_how != NO; }
/* The game is about to go online: may it, with the mods that are on? */
int duo_mods_ready(void) {
  if (g_how == NO) return 0;
  if (g_how == READING) { pthread_join(g_reader, NULL); g_how = g_n < 0 ? BAD : GOOD; isaac_log("[net] with mods: %d of them count", g_n); if (g_how == GOOD) duo_net_mods(g_list, g_n); }
  if (g_how == BAD) duo_net_mods(NULL, -1);
  return g_how == GOOD;
}
/* Is there any, but for the ones that do not count? One that could not be read is one. */
int duo_mods_any(void) { return duo_mods_ready() ? g_n > 0 : g_how == BAD; }
