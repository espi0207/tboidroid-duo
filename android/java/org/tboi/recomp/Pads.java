/* TboiDroid Duo, Copyright (C) 2026 espi0207 <https://github.com/espi0207/tboidroid-duo>
 * SPDX-License-Identifier: GPL-3.0-only */
package org.tboi.recomp;

import java.util.HashMap;
import java.util.Map;

/**
 * Which of the game's four controllers each pad is, to play together on one device (issue #21). The first, 0, is the device
 * itself: the glass, the lower screen and the pad it has in it. Each pad that is connected is one of the others, and keeps its
 * place if it goes and comes back. Without that option all of them are 0, so that one can go from a pad to another.
 */
final class Pads {
    static final int MAX = 4;

    /** What one of them has pressed. */
    static final class One {
        final PadHeld held = new PadHeld();
        int lx, ly, rx, ry;
        boolean quitSent;                                   // Start and Select together
        void clear() { held.clear(); lx = ly = rx = ry = 0; }
    }

    final boolean each;
    private final One[] all = { new One(), new One(), new One(), new One() };
    private final Map<Integer, Integer> places = new HashMap<Integer, Integer>();      // by Android's number, which changes on reconnecting
    private final Map<Integer, String> names = new HashMap<Integer, String>();         // the real ones there, by that number
    private final String[] left = new String[MAX];                                     // the name of the real one that last left each place, and when
    private final long[] leftAt = new long[MAX];
    static final long SWAP_MS = 1000;
    private final String[] last = new String[MAX];                                     // who was there last, by what does not change

    Pads(boolean each) { this.each = each; }

    One at(int place) { return all[place]; }
    int of(int id) { Integer p = places.get(id); return p == null ? 0 : p; }

    /** A pad that is there: its place. ours: it is part of this device. */
    int came(int id, String who, boolean ours) {
        Integer had = places.get(id);
        if (had != null) return had;
        int p = !each || ours ? 0 : free(who);
        places.put(id, p);
        if (p > 0) last[p] = who;
        return p;
    }

    /**
     * AYN's consoles put a copy in the place of one of the pads connected to them, with its name: the copy comes and the pad goes, in
     * either order. If that pad is unplugged they do the same with another that was there, which would look like two that go and one that
     * comes. The copy gets the place of the pad it is of.
     */
    int copied(int id, String name, long now) {
        Integer had = places.get(id);
        if (had != null) return had;
        int p = -1;
        if (each) {
            for (Map.Entry<Integer, String> e : names.entrySet()) if (e.getValue().equals(name)) p = Math.max(p, of(e.getKey()));
            for (int q = MAX - 1; p < 0 && q > 0; q--) if (name.equals(left[q]) && now - leftAt[q] < SWAP_MS && (there() >> q & 1) == 0) p = q;
        }
        if (p < 0) return came(id, name, false);
        places.put(id, p);
        return p;
    }
    /** As came, for a real one: with its name, for copied. */
    int came(int id, String who, boolean ours, String name) {
        int p = came(id, who, ours);
        if (p > 0 && name != null) names.put(id, name);
        return p;
    }

    private int free(String who) {
        int taken = there(), some = 0, empty = 0;
        for (int p = MAX - 1; p > 0; p--) {
            if ((taken >> p & 1) != 0) continue;
            if (last[p] != null && last[p].equals(who)) return p;
            some = p;
            if (last[p] == null) empty = p;                 // nobody is to come back to it
        }
        return empty > 0 ? empty : some;
    }

    /** One that is no longer: the place it had, with all let go, or -1. */
    int went(int id) { return went(id, 0); }
    int went(int id, long now) {
        Integer p = places.remove(id);
        String name = names.remove(id);
        if (p == null) return -1;
        all[p].clear();
        left[p] = name; leftAt[p] = now;
        return p;
    }

    /** The places with somebody, a bit each. This device is always there. */
    int there() { int m = 1; for (int p : places.values()) m |= 1 << p; return m; }

    void clear() { for (One o : all) o.clear(); }

    /** One of those copies: it has the maker and model of the console's own pad, and another's name. */
    static boolean copy(String name, int vendor, int product) { return vendor == 0x2020 && product == 0x0111 && name != null && !PadButtons.own(name); }

    /** Whether a pad is part of this device. Android's word is not enough: the Thor's says it comes from outside. If it is not known here,
     *  it is one more pad, and the glass goes with whoever began the run all the same (android_input.c). */
    static boolean ours(String name, boolean external) { return !external || PadButtons.own(name) || name != null && name.startsWith("Retroid"); }
}
