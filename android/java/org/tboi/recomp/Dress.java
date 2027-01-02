/* TboiDroid Duo, Copyright (C) 2026 espi0207 <https://github.com/espi0207/tboidroid-duo>
 * SPDX-License-Identifier: GPL-3.0-only */
package org.tboi.recomp;

import android.app.AlertDialog;
import android.content.res.ColorStateList;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.InsetDrawable;
import android.graphics.drawable.StateListDrawable;
import android.view.View;
import android.view.ViewGroup;
import android.view.Window;
import android.widget.Button;
import android.widget.ListView;
import android.widget.TextView;

/** The system's questions, in the menu's clothes: they keep doing what they do with a pad, a keyboard and a screen reader. */
final class Dress {
    /** The menu's letters and colours: `call` is the one of what a question is for. */
    static final class Look { Typeface title, strong, body; int back, line, words, soft, call, onCall; float round; }

    private Dress() { }

    /** The menu's own (Launcher). */
    static Look menu(android.content.Context c) {
        Look k = new Look();
        k.title = k.strong = Typeface.createFromAsset(c.getAssets(), "fonts/NationalPark-Bold.ttf"); k.body = Typeface.createFromAsset(c.getAssets(), "fonts/NationalPark-Regular.ttf"); k.round = 14;
        k.back = 0xFF231829; k.line = 0xFF4E3B53; k.words = 0xFFF6EDE4; k.soft = 0xFFC3AFC1; k.call = 0xFFE8705A; k.onCall = 0xFF231629;
        return k;
    }

    static AlertDialog on(AlertDialog d, Look k) {
        d.setOnKeyListener((x, code, e) -> { android.view.KeyEvent t = MenuPad.turned(e); return t != null && (d.dispatchKeyEvent(t) || true); });
        Window w = d.getWindow();
        if (w == null) return d;
        float dp = d.getContext().getResources().getDisplayMetrics().density;
        GradientDrawable box = new GradientDrawable();
        box.setColor(k.back); box.setCornerRadius(k.round * dp); box.setStroke(Math.round(dp), k.line);
        w.setBackgroundDrawable(new InsetDrawable(box, Math.round(16 * dp)));
        w.setDimAmount(.68f);
        int id = d.getContext().getResources().getIdentifier("alertTitle", "id", "android");
        View title = id == 0 ? null : d.findViewById(id), said = d.findViewById(android.R.id.message);
        if (title instanceof TextView) { ((TextView) title).setTypeface(k.title); ((TextView) title).setTextColor(k.words); ((TextView) title).setTextSize(22); }
        if (said instanceof TextView) { ((TextView) said).setTypeface(k.body); ((TextView) said).setTextColor(k.soft); ((TextView) said).setTextSize(15); ((TextView) said).setLineSpacing(0, 1.12f); }
        for (int which : new int[] { AlertDialog.BUTTON_POSITIVE, AlertDialog.BUTTON_NEGATIVE, AlertDialog.BUTTON_NEUTRAL }) {
            Button b = d.getButton(which);
            if (b == null || b.getVisibility() != View.VISIBLE) continue;
            boolean main = which == AlertDialog.BUTTON_POSITIVE;
            // the bar the buttons are in took the pad's focus, and Android painted it lighter: the focus is for the button
            for (android.view.ViewParent p = b.getParent(); p instanceof ViewGroup && p != w.getDecorView(); p = p.getParent()) if (((View) p).isFocusable()) ((View) p).setFocusable(false);
            b.setTypeface(k.strong); b.setAllCaps(false); b.setTextSize(15); b.setLetterSpacing(0);
            b.setTextColor(main ? k.onCall : k.words);
            StateListDrawable s = new StateListDrawable();
            s.addState(new int[] { android.R.attr.state_pressed }, plate(k, dp, main ? k.soft : k.line, 0));
            s.addState(new int[] { android.R.attr.state_focused }, plate(k, dp, main ? k.call : 0, main ? k.words : k.call));
            s.addState(new int[0], plate(k, dp, main ? k.call : 0, 0));
            b.setBackground(new InsetDrawable(s, 0, Math.round(4 * dp), 0, Math.round(4 * dp)));
            b.setMinHeight(Math.round(48 * dp));
            b.setPadding(Math.round(16 * dp), 0, Math.round(16 * dp), 0);
            if (main && b.getLayoutParams() instanceof ViewGroup.MarginLayoutParams) { ((ViewGroup.MarginLayoutParams) b.getLayoutParams()).setMarginStart(Math.round(8 * dp)); b.requestLayout(); }
        }
        ListView l = d.getListView();
        if (l != null) {
            StateListDrawable s = new StateListDrawable();
            s.addState(new int[0], plate(k, dp, k.line, 0));
            l.setSelector(s);
            l.setOnHierarchyChangeListener(new ViewGroup.OnHierarchyChangeListener() {
                @Override public void onChildViewAdded(View p, View c) { row(c, k); }
                @Override public void onChildViewRemoved(View p, View c) { }
            });
            for (int i = 0; i < l.getChildCount(); i++) row(l.getChildAt(i), k);
        }
        return d;
    }

    /** Over the game while it cannot be played: what it is doing, and something that turns. */
    static View busy(android.content.Context c, String what) {
        Look k = menu(c);
        float dp = c.getResources().getDisplayMetrics().density;
        android.widget.LinearLayout box = new android.widget.LinearLayout(c);
        box.setGravity(android.view.Gravity.CENTER_VERTICAL);
        box.setPadding(Math.round(16 * dp), Math.round(10 * dp), Math.round(20 * dp), Math.round(10 * dp));
        GradientDrawable g = plate(k, dp, k.back, 0);
        g.setStroke(Math.round(dp), k.line);
        box.setBackground(g);
        android.widget.ProgressBar turn = new android.widget.ProgressBar(c);
        turn.setIndeterminateTintList(ColorStateList.valueOf(k.call));
        box.addView(turn, Math.round(24 * dp), Math.round(24 * dp));
        TextView t = new TextView(c);
        t.setText(what); t.setTypeface(k.strong); t.setTextColor(k.words); t.setTextSize(16);
        t.setPadding(Math.round(12 * dp), 0, 0, 0);
        box.addView(t);
        return box;
    }

    private static void row(View v, Look k) {
        if (v instanceof TextView) { ((TextView) v).setTypeface(k.strong); ((TextView) v).setTextColor(ColorStateList.valueOf(k.words)); ((TextView) v).setTextSize(16); }
    }

    private static GradientDrawable plate(Look k, float dp, int color, int ring) {
        GradientDrawable g = new GradientDrawable();
        g.setColor(color); g.setCornerRadius(k.round * dp * .7f);
        if (ring != 0) g.setStroke(Math.round(2 * dp), ring);
        return g;
    }
}
