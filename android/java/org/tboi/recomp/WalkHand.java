/* TboiDroid Duo, Copyright (C) 2026 espi0207 <https://github.com/espi0207/tboidroid-duo>
 * SPDX-License-Identifier: GPL-3.0-only */
package org.tboi.recomp;

/**
 * TboiDroid Duo: which of the fingers on the walking side is the thumb. The edge of a hand holding a tablet touches the glass
 * too, and it used to take the stick from the thumb and give it back with the centre somewhere else: Isaac stopped, or turned
 * round on his own (issue #19). No Android in here, so that it can be tried on its own (WalkHandTest).
 *
 * A finger that has walked keeps the stick until it is lifted. Before that, it goes to the first that moves. The others do
 * nothing, except one that had just landed when the thumb was lifted: that is a thumb taking over from the other.
 */
final class WalkHand {
    static final long SWAP_MS = 400;
    private static final int MAX = 10, NOBODY = -1;

    final ThumbStick stick = new ThumbStick(false);
    private float reach = 1, dead;
    private int holder = NOBODY;
    private boolean walked;
    /** The fingers there, and where and when each landed. */
    private final int[] id = new int[MAX];
    private final float[] sx = new float[MAX], sy = new float[MAX], x = new float[MAX], y = new float[MAX];
    private final long[] at = new long[MAX];
    private final boolean[] out = new boolean[MAX];
    /** Who was walking when the game paused, and the centre it had. */
    private int was = NOBODY;
    private float wasX, wasY;

    WalkHand() { java.util.Arrays.fill(id, NOBODY); }

    void size(float reach, float dead, boolean fixed) { this.reach = reach; this.dead = dead; stick.size(reach, dead, fixed); }

    /** A finger lands; the stick's centre would be at ox, oy. sure: it is a thumb (it landed on the stick as drawn). */
    void down(int finger, float ox, float oy, float px, float py, long now, boolean sure) {
        int i = slot(finger);
        if (i < 0) i = slot(NOBODY);
        if (i < 0) return;
        if (finger == was) was = NOBODY;
        id[i] = finger; sx[i] = ox; sy[i] = oy; x[i] = px; y[i] = py; at[i] = now; out[i] = false;
        if (holder == NOBODY || sure && !walked) take(i, sure);
        else if (walked) out[i] = true;
    }

    /** False if it is not one of ours. */
    boolean move(int finger, float px, float py) {
        int i = slot(finger);
        if (i < 0) return false;
        float far = (float) Math.hypot(px - sx[i], py - sy[i]);
        x[i] = px; y[i] = py;
        if (i != holder) {
            if (out[i] || walked || far <= dead) return true;
            take(i, false);
        }
        stick.move(px, py);
        if (!walked && far >= reach * 0.5f) walks();
        return true;
    }

    void up(int finger, long now) {
        if (finger == was) was = NOBODY;
        int i = slot(finger);
        if (i < 0) return;
        id[i] = NOBODY;
        if (i != holder) return;
        letGo();
        int next = NOBODY;
        for (int k = 0; k < MAX; k++) if (id[k] != NOBODY && now - at[k] <= SWAP_MS && (next == NOBODY || at[k] > at[next])) next = k;
        if (next != NOBODY) take(next, false);
    }

    /** The game stops or goes on: nobody walks, but a thumb that stays on the glass will go on from the same centre. */
    void pause() {
        if (holder != NOBODY && walked) { was = id[holder]; wasX = stick.cx; wasY = stick.cy; }
        java.util.Arrays.fill(id, NOBODY);
        letGo();
    }
    /** After a pause, a finger that never left: true if it was the one walking. */
    boolean goesOn(int finger, float px, float py, long now) {
        if (finger == NOBODY || finger != was) return false;
        down(finger, wasX, wasY, px, py, now, true);
        return true;
    }
    /** Every finger has been lifted. */
    void forget() { was = NOBODY; }

    private void take(int i, boolean sure) { holder = i; walked = false; stick.down(sx[i], sy[i], x[i], y[i]); if (sure) walks(); }
    private void walks() { walked = true; for (int k = 0; k < MAX; k++) if (k != holder) out[k] = true; }
    private void letGo() { holder = NOBODY; walked = false; stick.up(); }
    private int slot(int finger) { for (int i = 0; i < MAX; i++) if (id[i] == finger) return i; return -1; }
}
