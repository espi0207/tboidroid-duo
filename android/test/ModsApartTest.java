package org.tboi.recomp;
import java.nio.charset.StandardCharsets;
public final class ModsApartTest {
    static int wrong, n;
    static void is(String what, String got, String want) { n++; if (!java.util.Objects.equals(got, want)) { wrong++; System.out.println("FAIL " + what + ":\n" + got + "\n-- not\n" + want); } }
    static ModsApart r(String s) { return ModsApart.read(s.getBytes(StandardCharsets.UTF_8), (k, a) -> k + java.util.Arrays.toString(a)); }
    public static void main(String[] a) {
        ModsApart m = r("guest\t\nmissing\tB\t2.0\t\nextra\tC\t\t1\nmissing\tÑu\t\t\nversion\tD\t2\t\ncontent\tE\t1\t1\n");
        is("mine: the title", m.title, "apart_you[]");
        is("mine: each kind once", m.text, "apart_missing_you[]\n· B 2.0\n· Ñu\n\napart_extra_you[]\n· C 1\n\napart_version_you[]\n· D: apart_versions_you[2, –]\n\napart_content[]\n· E 1\n\napart_help[]");
        m = r("host\tBea\nextra\tC\t\t1\nmore\t161\t\t\n");
        is("theirs: the title", m.title, "apart_them[Bea]"); is("theirs", m.text, "apart_extra_them[]\n· C 1\n\napart_more[161]\n\napart_help[]");
        is("another order", r("guest\t\norder\tA\tA\tZZ A\n").text, "apart_order[]\n· apart_names_you[A, ZZ A]\n\napart_help[]"); is("theirs, in another order", r("host\tBea\norder\tA\tA\tZZ A\n").text, "apart_order[]\n· apart_names_them[A, ZZ A]\n\napart_help[]");
        is("an app from before", r("host\tBea\nolder\t\t\t\n").text, "apart_older[]"); is("not read", r("guest\t\nunread\t\t\t\n").text, "apart_unread[]");
        for (String s : new String[] { "", "guest", "guest\t\n", "x\ty\nmissing\tA\t1\t\n", "guest\t\nodd\tA\t1\t\n", "guest\t\nmissing\tA\n", "guest\t\nmore\tmany\t\t\n" }) is("nonsense: " + s, r(s) == null ? null : "something", null);
        is("nothing", ModsApart.read(null, null) == null ? null : "something", null);
        System.out.println("ModsApartTest: " + (wrong == 0 ? "ok" : "FAILED") + ", " + n + " checks"); if (wrong != 0) System.exit(1);
    }
}
