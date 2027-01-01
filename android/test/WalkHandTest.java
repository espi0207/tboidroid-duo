/* TboiDroid Duo, Copyright (C) 2026 espi0207 <https://github.com/espi0207/tboidroid-duo>
 * SPDX-License-Identifier: GPL-3.0-only */
package org.tboi.recomp;

/** javac -d out ThumbStick.java WalkHand.java WalkHandTest.java && java -cp out org.tboi.recomp.WalkHandTest */
public final class WalkHandTest {
    private static int bad, all;
    private static long t;
    private static void is(String what, boolean ok) { all++; if (!ok) { bad++; System.out.println("BAD  " + what); } }
    private static WalkHand hand(boolean fixed) { WalkHand h = new WalkHand(); h.size(88, 14, fixed); t = 1000; return h; }
    private static void down(WalkHand h, int f, float x, float y) { h.down(f, x, y, x, y, t, false); }
    private static void drag(WalkHand h, int f, float x0, float y0, float x1, float y1) {
        for (int i = 1; i <= 20; i++) { t += 10; h.move(f, x0 + (x1 - x0) * i / 20, y0 + (y1 - y0) * i / 20); }
    }
    private static boolean right(WalkHand h) { return h.stick.x > .5; }
    private static boolean still(WalkHand h) { return h.stick.x == 0 && h.stick.y == 0; }
    private static WalkHand walking() { WalkHand h = hand(false); down(h, 0, 300, 800); drag(h, 0, 300, 800, 420, 800); return h; }

    public static void main(String[] a) {
        WalkHand h = walking(); is("a thumb walks", right(h));
        h.up(0, t); is("lifting stops", still(h));

        h = walking(); down(h, 1, 220, 960); is("a hand that touches stops nothing", right(h));
        drag(h, 1, 220, 960, 150, 960); is("nor turns him round when it slides", right(h));
        h.up(1, t); drag(h, 0, 420, 800, 385, 800); is("and with it gone, easing off is not turning round", h.stick.x > 0);

        h = hand(false); down(h, 1, 220, 960); t += 500; down(h, 0, 300, 800); drag(h, 0, 300, 800, 420, 800); is("a hand resting from before leaves the stick to the thumb", right(h));
        h.up(0, t); is("and does not take it", still(h)); drag(h, 1, 220, 960, 150, 960); is("even if it slides after", still(h));
        down(h, 2, 300, 800); drag(h, 2, 300, 800, 420, 800); is("the thumb comes back to it", right(h));

        h = hand(false); down(h, 1, 220, 960); drag(h, 1, 220, 960, 244, 960); t += 500; down(h, 0, 300, 800); drag(h, 0, 300, 800, 420, 800);
        is("a hand that only shifted a little does not keep the thumb out", right(h));

        h = walking(); t += 50; down(h, 1, 300, 700); t += 60; h.up(0, t); drag(h, 1, 300, 700, 180, 700); is("one thumb after another", h.stick.x < -.5);

        h = walking(); h.pause(); is("a pause stops", still(h)); h.pause();
        is("the thumb goes on", h.goesOn(0, 420, 800, t) && right(h)); drag(h, 0, 420, 800, 385, 800); is("from the same centre", h.stick.x > 0);
        h = walking(); h.pause(); h.up(0, t); is("lifted in the pause, it is another thumb", !h.goesOn(0, 420, 800, t));
        h = walking(); h.pause(); h.forget(); is("and so after lifting them all", !h.goesOn(0, 420, 800, t));

        h = hand(true); h.down(0, 240, 800, 320, 800, t, true); is("on a fixed stick it walks at once", right(h));
        t += 500; h.down(1, 240, 800, 60, 960, t, false); drag(h, 1, 60, 960, 20, 960); is("and a hand elsewhere takes nothing", right(h));
        h = hand(true); h.down(1, 240, 800, 60, 960, t, false); t += 500; h.down(0, 240, 800, 320, 800, t, true); is("the thumb on the stick wins over a hand", right(h));

        // ten fingers coming and going: whoever is left, nothing keeps walking with no finger on the glass
        java.util.Random r = new java.util.Random(19);
        for (int n = 0; n < 20000; n++) {
            h = n % 2 == 0 ? hand(false) : hand(true); int on = 0;
            for (int i = 0; i < 40; i++) {
                int f = r.nextInt(12); float x = r.nextInt(900), y = r.nextInt(1000); t += r.nextInt(300);
                int what = r.nextInt(10);
                if (what < 3) { h.down(f, x, y, x, y, t, r.nextInt(5) == 0); on |= 1 << f; }
                else if (what < 8) h.move(f, x, y);
                else if (what < 9) { h.up(f, t); on &= ~(1 << f); }
                else h.pause();
                if (!(Math.hypot(h.stick.x, h.stick.y) < 1.0001)) { is("never over 1", false); break; }
            }
            for (int f = 0; f < 12; f++) h.up(f, t += 1000);
            if (!still(h) || h.stick.on) { is("nothing walks without fingers", false); break; }
        }
        is("ten fingers", true);
        System.out.println((all - bad) + " of " + all + " right"); if (bad > 0) System.exit(1);
    }
}
