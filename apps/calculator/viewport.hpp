#pragma once

// Raw dimensions are display observations. Only XAML's measured root
// decides the layout. Never infer a successful resize from the request.
struct ViewportTrial {
    unsigned samples = 0, raw_w = 0, raw_h = 0;
    bool target = false;
    enum Action { Ignore, Observe, Resize };

    Action sample(unsigned w, unsigned h, double scale) {
        if (!samples || !(scale >= 1 && scale <= 5)) return Ignore;
        const bool stock = w == 1440 && h == 2560;
        const bool fold = (w == 1968 && h >= 1984 && h <= 2184) ||
                          (w == 1080 && h >= 2320 && h <= 2520);
        if ((!stock && !fold) || (w == raw_w && h == raw_h)) return Ignore;
        if (fold && (target || raw_w != 1440)) return Ignore;
        raw_w = w;
        raw_h = h;
        if (fold) target = true;
        return target ? Resize : Observe;
    }
    bool beside(double w, double h) const {
        // Standard keys get 5/8 of the width, history gets the rest.
        return w > h || (samples && w >= 480 && h >= 360 && w >= 0.8 * h);
    }
};
