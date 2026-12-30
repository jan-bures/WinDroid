package run.w10m.app;

import java.util.Map;

/** Immutable launch permissions and one foreground-only request for this connection. */
public final class DisplaySession {
    public final boolean samples, range, trial, viewport;
    final int width, height;
    private long until;
    private boolean spent;

    DisplaySession(boolean record, boolean range, boolean requested, boolean setupComplete) {
        this(record, range, requested, setupComplete, 1440, 2560);
    }

    static boolean panel(int w, int h) {
        return (w == 1968 && h == 2184) || (w == 1080 && h == 2520);
    }

    DisplaySession(boolean record, boolean range, boolean requested, boolean setupComplete, int w, int h) {
        boolean boot = record && !range && !requested && setupComplete && panel(w, h);
        width = boot ? w : 1440;
        height = boot ? h : 2560;
        this.samples = record || range;
        this.range = range;
        this.viewport = !boot && record && !range && !requested && setupComplete;
        this.trial = requested && range && setupComplete;
    }

    boolean stopAfterExit() { return panel(width, height); }

    // A generation is local to one kernel. Serialize detachment with delivery,
    // including the callback, so an old reader cannot reach the next surface.
    static final class Frames<L,F> {
        private volatile L owner;
        private volatile F latest;
        L owner() { return owner; }
        F latest() { return latest; }
        synchronized void attach(L link) {
            if (owner != null || link == null) throw new IllegalStateException();
            owner = link;
        }
        synchronized void detach() {
            owner = null;
            latest = null;
        }
        synchronized boolean deliver(L sender, F frame, Runnable show) {
            if (sender == null || owner != sender) return false;
            boolean first = latest == null;
            latest = frame;
            show.run();
            return first;
        }
    }

    boolean canArm() { return range && !trial; }

    // UI thread only. No stored preference, delayed retry or replay after reconnection.
    boolean armViewport(long now) {
        if (!viewport || spent || now < 0 || now >= Long.MAX_VALUE - 10000) return false;
        until = now + 10000;
        return true;
    }

    boolean pendingViewport() { return until != 0; }
    boolean usedViewport() { return spent; }
    void cancelViewport() { until = 0; }

    String consumeViewport(long now, int w, int h, int drawnW, int drawnH, long generation) {
        long end = until;
        until = 0;
        if (!viewport || spent || end == 0 || now >= end || now < end - 10000 ||
                drawnW != 1440 || drawnH != 2560 || generation <= 0 ||
                !((w == 1080 && h >= 2320 && h <= 2520) || (w == 1968 && h >= 1984 && h <= 2184))) return null;
        spent = true;
        return "?live " + w + " " + h + " " + generation;
    }

    void configure(Map<String, String> env) {
        // Sampling alone never publishes a mode or redirects a resource.
        env.remove("POCKETNT_LAB_BOOT_PANEL");
        if (panel(width, height)) env.put("POCKETNT_LAB_BOOT_PANEL", width + "x" + height);
        env.remove("POCKETNT_LAB_VIEWPORT");
        if (viewport) env.put("POCKETNT_LAB_VIEWPORT", "1");
        env.remove("POCKETNT_LIVE_MODE_NOTIFY");
        env.remove("POCKETNT_RESOURCE_FALLBACK");
        env.remove("POCKETNT_DISPLAY_PROBE");
        env.remove("POCKETNT_READ_SCALE_RANGE");
        env.remove("POCKETNT_TRIAL_STEP");
        if (samples) env.put("POCKETNT_DISPLAY_PROBE", "1");
        if (range) env.put("POCKETNT_READ_SCALE_RANGE", "1");
        if (trial) env.put("POCKETNT_TRIAL_STEP", "-1");
    }
}
