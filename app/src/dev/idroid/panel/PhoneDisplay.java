// SPDX-License-Identifier: GPL-3.0-or-later
package dev.idroid.panel;

/** The phone's logical size and the pixels drawn per point, fixed for one boot. */
final class PhoneDisplay {
    static final String PREFS = "phone-display", WIDTH = "points", SCALE = "scale";
    static final int AUTO = -1;
    static final int[] WIDTHS = {320, 346, 390, 460, 520};
    final int points, quality, scale, width, height;
    /** The panel of a phone other than the iPhone 14 (the XS's): its own width, and no other. */
    final boolean own;
    private final int tall;

    PhoneDisplay(int requested, int quality) {
        this(requested, quality, false);
    }

    PhoneDisplay(int requested, int quality, boolean saving) {
        // Round in points first so both backing scales have the same layout and even pixels.
        this(valid(requested), 2 * Math.round(valid(requested) * 422f / 390f), quality, saving, false);
    }

    private PhoneDisplay(int points, int tall, int quality, boolean saving, boolean own) {
        this.points = points;
        this.tall = tall;
        this.own = own;
        this.quality = quality == AUTO || quality == 2 ? quality : 3;
        scale = this.quality == AUTO ? (saving ? 2 : 3) : this.quality;
        width = points * scale;
        height = tall * scale;
    }

    private static int valid(int requested) {
        for (int w : WIDTHS) if (w == requested) return w;
        return 390;
    }

    /** What a phone draws: the iPhone 14 at the width asked for, another at its own (a panel at 3x). */
    static PhoneDisplay of(boolean iPhone14, int panelWidth, float aspect, int requested, int quality, boolean saving) {
        return iPhone14 ? new PhoneDisplay(requested, quality, saving)
                : new PhoneDisplay(panelWidth / 3, Math.round(panelWidth / aspect) / 3, quality, saving, true);
    }

    /** The same size at another quality. */
    PhoneDisplay at(int quality) { return new PhoneDisplay(points, tall, quality, false, own); }

    String spec() { return mode() + "@" + scale; }

    PhoneDisplay effective(java.util.List<String> args) {
        int i = args.lastIndexOf("--phone-display");
        if (i < 0 && quality == AUTO && args.contains("--panel")) return null;
        if (i < 0) return standard() ? null : this;
        if (i + 1 < args.size()) {
            for (int w : own ? new int[]{points} : WIDTHS) for (int s = 2; s <= 3; s++) {
                PhoneDisplay candidate = own ? at(s) : new PhoneDisplay(w, s);
                if (candidate.spec().equals(args.get(i + 1))) return candidate;
            }
        }
        throw new IllegalArgumentException("Invalid --phone-display");
    }

    boolean standard() { return (own || points == 390) && scale == 3; }
    String mode() { return width + "x" + height; }
}
