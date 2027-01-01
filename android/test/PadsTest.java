/* TboiDroid Duo, Copyright (C) 2026 espi0207 <https://github.com/espi0207/tboidroid-duo>
 * SPDX-License-Identifier: GPL-3.0-only */
package org.tboi.recomp;

final class PadsTest {
    static int bad, done;
    static void is(String what, int got, int want) { done++; if (got != want) { bad++; System.out.println("BAD  " + what + ": " + got + ", not " + want); } }
    static final boolean OURS = true, THEIRS = false;

    public static void main(String[] a) {
        // off: as ever, all of them are Isaac
        Pads p = new Pads(false);
        is("off: one", p.came(10, "a", THEIRS), 0); is("off: another", p.came(11, "b", THEIRS), 0); is("off: only this device is there", p.there(), 1);
        // issue #21: two pads are two players
        p = new Pads(true);
        is("nobody yet, but this device", p.there(), 1);
        is("the console's own pad", p.came(9, "own", OURS), 0);
        is("a pad", p.came(10, "a", THEIRS), 1); is("another", p.came(11, "b", THEIRS), 2); is("the three are there", p.there(), 7);
        is("seen again: the same place", p.came(10, "a", THEIRS), 1); is("whose is a key", p.of(11), 2); is("one never seen", p.of(99), 0);
        is("a third", p.came(12, "c", THEIRS), 3); is("the game has no more places: with this device", p.came(13, "d", THEIRS), 0); is("all there", p.there(), 15);
        // one runs out of battery and comes back, with another number
        is("gone", p.went(10), 1); is("its place is empty", p.there(), 13); is("gone already", p.went(10), -1);
        is("it comes back to its place", p.came(20, "a", THEIRS), 1);
        // both go, and come back the other way round
        p.went(20); p.went(11); is("the second first", p.came(21, "b", THEIRS), 2); is("and then the first", p.came(22, "a", THEIRS), 1);
        // a new one leaves the place of who is away for them while there is another
        p = new Pads(true); p.came(1, "a", THEIRS); p.went(1);
        is("somebody else's pad", p.came(2, "b", THEIRS), 2); is("the one that was away", p.came(3, "a", THEIRS), 1);
        p = new Pads(true); p.came(1, "a", THEIRS); p.came(2, "b", THEIRS); p.came(3, "c", THEIRS); p.went(1);
        is("with no other, it takes it", p.came(4, "d", THEIRS), 1); is("and who was away waits with this device", p.came(5, "a", THEIRS), 0);
        // what each holds is their own
        p = new Pads(true); p.came(1, "a", THEIRS); p.came(2, "b", THEIRS);
        p.at(1).held.key(96, 0x1000, true); p.at(1).lx = 5; p.at(2).held.key(97, 0x2000, true);
        is("the first", p.at(1).held.buttons(), 0x1000); is("the second", p.at(2).held.buttons(), 0x2000); is("this device", p.at(0).held.buttons(), 0);
        p.went(1); is("one that goes lets go of all", p.at(1).held.buttons() + p.at(1).lx, 0); is("and not for the other", p.at(2).held.buttons(), 0x2000);
        p.clear(); is("all let go", p.at(2).held.buttons(), 0); is("but still there", p.there(), 5);
        // whatever comes and goes, nobody shares a place, nor is anyone in two
        java.util.Random r = new java.util.Random(21);
        for (int round = 0; round < 2000; round++) {
            p = new Pads(true);
            java.util.Map<Integer, Integer> where = new java.util.HashMap<Integer, Integer>();
            for (int step = 0; step < 40; step++) {
                int id = r.nextInt(7);
                if (r.nextBoolean()) where.put(id, p.came(id, "pad" + id, THEIRS)); else { Integer w = where.remove(id); is("went", p.went(id), w == null ? -1 : w); }
                int seen = 1;
                for (int s : where.values()) if (s > 0) { is("nobody else there", seen >> s & 1, 0); seen |= 1 << s; }
                is("who is there", p.there(), seen);
                for (int k : where.keySet()) is("where", p.of(k), where.get(k));
            }
        }
        // the Thor: a copy takes the place of a pad, and when that one goes, of the other (as measured on one)
        for (int same = 0; same < 2; same++) {
            String a1 = "pad A", b1 = same == 1 ? a1 : "pad B", w = same == 1 ? "alike: " : "";
            p = new Pads(true);
            is(w + "one is connected", p.came(71, "a", THEIRS, a1), 1); is(w + "its copy", p.copied(72, a1, 10), 1); is(w + "it goes, and nothing changes", p.went(71, 20), 1); is(w + "  really", p.there(), 3);
            is(w + "another", p.came(73, "b", THEIRS, b1), 2); is(w + "both", p.there(), 7);
            p.at(2).held.key(96, 0x1000, true);
            is(w + "the first is unplugged", p.went(72, 5000), 1); is(w + "only that one", p.there(), 5); is(w + "the copy is now of the other", p.copied(74, b1, 5010), 2);
            p.went(73, 5020); is(w + "who goes on in their place", p.there(), 5); is(w + "whose are its keys", p.of(74), 2); is(w + "with nothing held", p.at(2).held.buttons(), 0);
            is(w + "the first comes back", p.came(75, "a", THEIRS, a1), 1); is(w + "both again", p.there(), 7);
            p = new Pads(true); p.came(71, "a", THEIRS, a1); p.went(71, 20);
            is(w + "the pad goes before its copy comes", p.copied(72, a1, 30), 1); p.came(73, "b", THEIRS, b1); p.went(72, 5000); p.went(73, 5005);
            is(w + "and the other too", p.copied(74, b1, 5010), 2); is(w + "one left", p.there(), 5);
        }
        p = new Pads(true); is("a copy that was there from the start", p.copied(5, "pad A", 0), 1); is("with another", p.came(6, "b", THEIRS, "pad B"), 2);
        p = new Pads(true); p.came(1, "a", THEIRS, "pad A"); p.went(1, 0); is("long after, it is somebody else", p.copied(2, "pad A", 9000), 2);
        p = new Pads(false); is("off: a copy", p.copied(5, "pad A", 0), 0); is("off: only this device", p.there(), 1);
        is("a copy of AYN's", Pads.copy("Xbox Wireless Controller", 0x2020, 0x0111) ? 1 : 0, 1); is("their own", Pads.copy("Odin Controller", 0x2020, 0x0111) ? 1 : 0, 0); is("a real one", Pads.copy("Xbox Wireless Controller", 0x045e, 0x0b13) ? 1 : 0, 0);
        // which pads are the console's own
        is("inside", Pads.ours("gpio-keys", false) ? 1 : 0, 1); is("the Thor's, that says it is from outside", Pads.ours("Odin Controller", true) ? 1 : 0, 1);
        is("Retroid's", Pads.ours("Retroid Pocket Controller", true) ? 1 : 0, 1); is("an Xbox one", Pads.ours("Xbox Wireless Controller", true) ? 1 : 0, 0); is("no name", Pads.ours(null, true) ? 1 : 0, 0);
        if (bad > 0) System.exit(1);
        System.out.println("good  pads, a player each: " + done + " checks");
    }
}
