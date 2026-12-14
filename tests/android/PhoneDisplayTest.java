// SPDX-License-Identifier: GPL-3.0-or-later
package dev.idroid.panel;

public final class PhoneDisplayTest {
    public static void main(String[] args) {
        if (!new PhoneDisplay(-1, 0).standard()) throw new AssertionError();
        if (!new PhoneDisplay(390, 3).mode().equals("1170x2532")) throw new AssertionError();
        if (!new PhoneDisplay(390, 2).mode().equals("780x1688")) throw new AssertionError();
        PhoneDisplay stock = new PhoneDisplay(390, 3);
        if (stock.effective(java.util.Collections.emptyList()) != null) throw new AssertionError();
        if (!stock.effective(java.util.Arrays.asList("--phone-display", stock.spec(),
                "--phone-display", "780x1688@2")).mode().equals("780x1688")) throw new AssertionError();
        try {
            stock.effective(java.util.Arrays.asList("--phone-display", "123x456@2"));
            throw new AssertionError();
        } catch (IllegalArgumentException expected) { }
        // The XS and the XS Max at their own size only: at 2x, the Max is the iPhone XR's 828x1792.
        for (int[] p : new int[][]{{1125, 2436, 750, 1624}, {1242, 2688, 828, 1792}}) {
            PhoneDisplay full = PhoneDisplay.of(false, p[0], (float) p[0] / p[1], 520, 3, false), fast = full.at(2);
            if (!full.spec().equals(p[0] + "x" + p[1] + "@3") || !fast.spec().equals(p[2] + "x" + p[3] + "@2"))
                throw new AssertionError(full.spec() + " " + fast.spec());
            if (full.effective(java.util.Collections.emptyList()) != null
                    || fast.effective(java.util.Collections.emptyList()) != fast) throw new AssertionError("own");
            if (!full.effective(java.util.Arrays.asList("--phone-display", fast.spec())).spec().equals(fast.spec()))
                throw new AssertionError("own override");
            try {
                full.effective(java.util.Arrays.asList("--phone-display", "780x1688@2"));
                throw new AssertionError("the iPhone 14's");
            } catch (IllegalArgumentException expected) { }
        }
        if (!PhoneDisplay.of(true, 1170, 0.5f, 460, 2, false).spec().equals(new PhoneDisplay(460, 2).spec()))
            throw new AssertionError("iPhone 14");
        for (int w : PhoneDisplay.WIDTHS) {
            PhoneDisplay fast = new PhoneDisplay(w, 2), full = new PhoneDisplay(w, 3);
            if (fast.height * 3 != full.height * 2 || fast.width * 3 != full.width * 2
                    || full.height % 2 != 0 || full.width % 2 != 0) throw new AssertionError(w);
            for (boolean saving : new boolean[]{false, true}) {
                PhoneDisplay auto = new PhoneDisplay(w, PhoneDisplay.AUTO, saving);
                if (auto.quality != PhoneDisplay.AUTO || !auto.spec().equals((saving ? fast : full).spec()))
                    throw new AssertionError(auto.spec());
                if (!new PhoneDisplay(w, 3, saving).spec().equals(full.spec())
                        || !new PhoneDisplay(w, 2, saving).spec().equals(fast.spec()))
                    throw new AssertionError("manual");
                if (auto.effective(java.util.Arrays.asList("--panel", "1170x2532@460")) != null)
                    throw new AssertionError("explicit panel");
                PhoneDisplay forced = saving ? full : fast;
                if (!auto.effective(java.util.Arrays.asList("--phone-display", forced.spec()))
                        .spec().equals(forced.spec())) throw new AssertionError("override");
                if ((auto.effective(java.util.Collections.emptyList()) == null) != (w == 390 && !saving))
                    throw new AssertionError("standard");
            }
            for (PhoneDisplay p : new PhoneDisplay[]{fast, full})
                System.out.println(p.mode() + "@" + p.scale);
        }
    }
}
