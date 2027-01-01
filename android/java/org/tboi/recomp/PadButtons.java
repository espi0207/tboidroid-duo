/* TboiDroid Duo, Copyright (C) 2026 espi0207 <https://github.com/espi0207/tboidroid-duo>
 * SPDX-License-Identifier: GPL-3.0-only */
package org.tboi.recomp;

/**
 * Which button of a pad says yes in the menus, of the app and of the game, and which one goes back (issue #10). The player can
 * choose by its place, the one on the right or the one at the bottom, for not all pads have the same letters there. Until they do,
 * it is as the letters say: A accepts and B goes back. To shoot only the place counts, whatever has been chosen.
 */
final class PadButtons {
    static final String PREF = "menu_accept";
    static final int BY_NAME = 0, RIGHT = 1, BOTTOM = 2;
    private static final int A = 96, B = 97, X = 99, Y = 100, START = 108;      // KeyEvent.KEYCODE_BUTTON_*

    /** What a button counts as in the menus. aOnRight: the pad has its A on the right, as Nintendo's, and not at the bottom. */
    static int menu(int choice, boolean aOnRight, int code) {
        boolean swap = choice == RIGHT ? !aOnRight : choice == BOTTOM && aOnRight;
        return !swap ? code : code == A ? B : code == B ? A : code;
    }

    /** In the app's own screens: the key that Android has to be given for this one. A keyboard's Esc goes back; Android itself only knows it in its dialogs. */
    static int app(int choice, boolean aOnRight, int code) {
        if (code == 111) return 4;                                              // KEYCODE_ESCAPE, KEYCODE_BACK
        int k = menu(choice, aOnRight, code);
        return k == code ? code : k == A ? 23 : 4;                              // KEYCODE_DPAD_CENTER
    }

    /** 1: yes. -1: back. 0: neither. */
    static int says(int choice, boolean aOnRight, int code) { int k = menu(choice, aOnRight, code); return k == A || k == START ? 1 : k == B ? -1 : 0; }

    /** The place of the button that accepts now. */
    static int shown(int choice, boolean aOnRight) { return choice == RIGHT || choice == BOTTOM ? choice : aOnRight ? RIGHT : BOTTOM; }

    /** Playing: the button that an Xbox pad has in that place, which is what the game goes by. */
    static int play(boolean aOnRight, int code) { return !aOnRight ? code : code == A ? B : code == B ? A : code == X ? Y : code == Y ? X : code; }

    /** The pad that AYN's consoles have in them. Any other plugged into one goes by the same maker and model there: the name is all there is to tell them. */
    static boolean own(String name) { return name != null && (name.startsWith("Odin") || name.startsWith("AYN")); }

    /** Whether a pad has its A on the right. The setting of AYN's consoles is of their own pad: one plugged into them is as Xbox's. */
    static boolean aOnRight(boolean setting, String name, boolean ownHere) { return setting && (own(name) || !ownHere); }

    /**
     * A key of a Nintendo pad named by its letter. Some Androids (the Thor's) do so, with A on the right, and others already give it by its
     * place, as an Xbox pad's: what Linux calls the button (304 bottom, 305 right, 307 top, 308 left) tells which, key by key.
     */
    static boolean letters(int vendor, int scan, int code) {
        return vendor == 0x057e && (scan == 304 && code == B || scan == 305 && code == A || scan == 307 && code == X || scan == 308 && code == Y);
    }

    /** By its name, a Nintendo pad. AYN's consoles give the copy they make of one (Pads.copy) with its letters, A on the right, whatever their setting. */
    static boolean nintendo(String name) { return name != null && (name.startsWith("Nintendo") || name.startsWith("Pro Controller") || name.startsWith("Joy-Con")); }

    /** An arrow of a keyboard, which shoots: Android gives it the same number as the cross of a pad, which walks. letters: it has an alphabet; sources: InputDevice.getSources(). */
    static boolean arrow(int code, boolean letters, int sources) { return code >= 19 && code <= 22 && letters && (sources & 0x401) != 0x401 && (sources & 0x1000010) != 0x1000010; }

    private PadButtons() { }
}
