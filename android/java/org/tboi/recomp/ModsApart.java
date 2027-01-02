/* TboiDroid Duo, Copyright (C) 2026 espi0207 <https://github.com/espi0207/tboidroid-duo>
 * SPDX-License-Identifier: GPL-3.0-only */
package org.tboi.recomp;

import java.nio.charset.StandardCharsets;

/** Two players whose mods are not the same: what duo_net_mods_said (duo_net.h) tells, in words for this player. */
final class ModsApart {
    /** The words: a name for each, and what goes in it. */
    interface Words { String of(String name, Object... in); }
    final String title, text;
    private ModsApart(String title, String text) { this.title = title; this.text = text; }

    /** Null: it is nothing that can be told. */
    static ModsApart read(byte[] said, Words w) {
        if (said == null) return null;
        String[] l = new String(said, StandardCharsets.UTF_8).split("\n");
        String[] head = l[0].split("\t", -1);
        if (head.length < 2 || l.length < 2 || !(head[0].equals("host") || head[0].equals("guest"))) return null;
        boolean them = head[0].equals("host");
        String side = them ? "_them" : "_you", title = them ? w.of("apart_them", head[1]) : w.of("apart_you"), more = "";
        StringBuilder b = new StringBuilder();
        for (String kind : new String[] { "missing", "extra", "version", "content", "order" }) {
            boolean any = false;
            for (int i = 1; i < l.length; i++) {
                String[] f = l[i].split("\t", -1);
                if (f.length != 4 || !f[0].equals(kind)) continue;
                if (!any) { any = true; b.append(b.length() > 0 ? "\n\n" : "").append(w.of("apart_" + kind + (kind.equals("content") || kind.equals("order") ? "" : side))); }
                if (kind.equals("order")) { b.append("\n· ").append(w.of("apart_names" + side, f[2], f[3])); continue; }
                b.append("\n· ").append(f[1]);
                if (kind.equals("version")) b.append(": ").append(w.of("apart_versions" + side, dash(f[2]), dash(f[3])));
                else if (!(f[2] + f[3]).isEmpty()) b.append(' ').append(f[2].isEmpty() ? f[3] : f[2]);
            }
        }
        for (int i = 1; i < l.length; i++) {
            String[] f = l[i].split("\t", -1);
            if (f[0].equals("older")) return new ModsApart(title, w.of("apart_older"));
            if (f[0].equals("unread")) return new ModsApart(w.of("apart_unread_title"), w.of("apart_unread"));
            if (f[0].equals("more") && f.length > 1 && f[1].matches("[0-9]{1,4}")) more = "\n\n" + w.of("apart_more", Integer.parseInt(f[1]));
        }
        if (b.length() == 0) return null;
        return new ModsApart(title, b + more + "\n\n" + w.of("apart_help"));
    }
    private static String dash(String v) { return v.isEmpty() ? "–" : v; }
}
