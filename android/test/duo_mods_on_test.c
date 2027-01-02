/* TboiDroid Duo, Copyright (C) 2026 espi0207 <https://github.com/espi0207/tboidroid-duo>
 * SPDX-License-Identifier: GPL-3.0-only */
/* duo_mods_on.c: which of the player's mods the others are told, and when the game may go online with them. */
#include "../duo_mods_on.c"
#include <stdarg.h>
static int wrong, n, told = -2; static char names[2000];
static void is(const char *what, long got, long want) { ++n; if (got != want) { ++wrong; printf("FAIL %s: %ld, not %ld (%s)\n", what, got, want, names); } }
void isaac_log(const char *f, ...) { (void)f; }
void duo_net_mods(const mod_one *m, int k) { told = k; names[0] = 0; for (int i = 0; i < k; ++i) { strcat(names, m[i].name); strcat(names, ";"); } }
static char D[600];
static void put(const char *rel, const char *words) { char p[1200]; snprintf(p, sizeof p, "%s/%s", D, rel); for (char *c = p + strlen(D) + 1; *c; ++c) if (*c == '/') { *c = 0; mkdir(p, 0755); *c = '/'; } FILE *f = fopen(p, "wb"); if (f) { fputs(words, f); fclose(f); } }
static void mod(const char *folder, const char *name) { char p[300], w[300]; snprintf(p, sizeof p, "mods/%s/metadata.xml", folder); snprintf(w, sizeof w, "<name>%s</name><version>1</version>", name); put(p, w); snprintf(p, sizeof p, "mods/%s/main.lua", folder); put(p, name); }
static int again(int on) { static char m[700]; snprintf(m, sizeof m, "%s/mods", D); setenv("ISAAC_NATIVE_MODS_DIR", m, 1); setenv("ISAAC_SAVE_DIR", D, 1); told = -2; names[0] = 0; duo_mods_start(on); return duo_mods_ready(); }
int main(int argc, char **argv) {
  snprintf(D, sizeof D, "%s", argc > 1 ? argv[1] : "."); mod("one_1", "One"); put("mods/empty_9/x/.keep", "");
  is("the player has not asked for it: the game's own rule", again(0), 0); is("  and nobody is told anything", told, -2);
  is("asked for", again(1), 1); is("  one", told, 1); is("  that one", strcmp(names, "One;"), 0);
  told = -2; is("the game asks again", duo_mods_ready(), 1); is("  it is not read twice", told, -2);
  mod("two_2", "Two"); put("mods/two_2/disable.it", ""); again(1); is("one that came turned off", strcmp(names, "One;"), 0);
  put("mod-state/two_2.on", ""); again(1); is("turned on in the game's menu", told, 2);
  put("mod-state/one_1.off", ""); again(1); is("and the other one off", strcmp(names, "Two;"), 0);
  mod("external item descriptions_836319872", "EID"); mod("Enhanced Boss Bars_2635267643", "EBB"); mod("ours", "Ours"); put("mods/ours/.isaacduo-version", "1");
  again(1); is("the ones that anybody may have do not count", strcmp(names, "Two;"), 0);
  put("mod-state/two_2.off", ""); { char p[700]; snprintf(p, sizeof p, "%s/mod-state/two_2.on", D); remove(p); } is("none left", again(1), 1); is("  is no mods", told, 0);
  put("mod-state/two_2.on", ""); { char p[700]; snprintf(p, sizeof p, "%s/mod-state/two_2.off", D); remove(p); snprintf(p, sizeof p, "%s/mods/two_2/main.lua", D); chmod(p, 0); } is("one that cannot be read: not online", again(1), 0); is("  and it is said", told, -1);
  printf("duo_mods_on_test: %s, %d checks\n", wrong ? "FAILED" : "ok", n); return wrong != 0;
}
