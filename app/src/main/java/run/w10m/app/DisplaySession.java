package run.w10m.app;

import java.util.Map;

/** Immutable launch permissions and one foreground-only request for this connection. */
public final class DisplaySession {
    public final boolean samples, range, trial, viewport, nativeViewport;
    final int width, height;
    private long until;
    private boolean spent;

    DisplaySession(boolean record, boolean range, boolean requested, boolean setupComplete) {
        this(record, range, requested, setupComplete, 1440, 2560);
    }

    static boolean panel(int w, int h) {
        return (w == 1968 && h == 2184) || (w == 1080 && h == 2520);
    }

    static boolean controlPanel(int w, int h) { return w == 1080 && h == 1920; }

    static boolean bootPanel(int w, int h) { return panel(w, h) || controlPanel(w, h); }

    DisplaySession(boolean record, boolean range, boolean requested, boolean setupComplete, int w, int h) {
        boolean boot = record && !range && !requested && setupComplete && bootPanel(w, h);
        width = boot ? w : 1440;
        height = boot ? h : 2560;
        this.samples = record || range;
        this.range = range;
        this.viewport = !boot && record && !range && !requested && setupComplete;
        this.nativeViewport = boot && panel(w, h);
        this.trial = requested && range && setupComplete;
    }

    boolean stopAfterExit() { return bootPanel(width, height); }

    // Only the explicit experimental native boot; never the normal stock
    // session, setup or live trial. This is input, not a navigation bar.
    boolean guestNavigation() { return panel(width, height) && samples && !range && !trial; }

    interface KeySink { void key(int code, boolean down); }
    public enum GuestShortcut {
        START(0x5B);
        private final int[] keys;
        GuestShortcut(int... keys) { this.keys = keys; }
        void send(KeySink sink) {
            for (int key : keys) sink.key(key, true);
            for (int i = keys.length - 1; i >= 0; --i) sink.key(keys[i], false);
        }
    }

    /** A single ordinary Back-button hold, scoped to the current guest link.
     * A stale timer or a new connection cannot release another hold. */
    static final class HeldBack<L> {
        static final int KEY = 0xA6;
        static final long MILLIS = 1000;
        static final class Press<L> {
            final L owner;
            Press(L owner) { this.owner = owner; }
        }
        private Press<L> active;
        boolean pending() { return active != null; }
        Press<L> begin(L owner, KeySink sink) {
            if (owner == null || active != null) return null;
            active = new Press<>(owner);
            sink.key(KEY, true);
            return active;
        }
        boolean release(Press<L> press, L owner, KeySink sink) {
            if (press == null || press != active || owner != press.owner) return false;
            active = null;
            sink.key(KEY, false);
            return true;
        }
        void releaseCurrent(L owner, KeySink sink) { release(active, owner, sink); }
        void cancel() { active = null; }
    }

    /** In-memory, single-use, matching-link restart request. A timeout,
     * crash, or unsolicited Windows restart never starts the alternate boot. */
    static final class PanelRestart<L> {
        static final class Target {
            final int width, height;
            Target(int w, int h) { width = w; height = h; }
        }
        private L owner;
        private Target target;
        boolean pending() { return target != null; }
        boolean arm(L link, int w, int h, int currentW, int currentH) {
            if (pending() || link == null || !panel(w,h) || (w == currentW && h == currentH)) return false;
            owner = link;
            target = new Target(w,h);
            return true;
        }
        void cancel() { owner = null; target = null; }
        Target consume(L sender, boolean closing, boolean orderlyShutdown) {
            if (sender == null || sender != owner) return null;
            Target chosen = closing && orderlyShutdown ? target : null;
            cancel();
            return chosen;
        }
    }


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
        if (!(viewport || nativeViewport) || spent || now < 0 || now >= Long.MAX_VALUE - 10000) return false;
        until = now + 10000;
        return true;
    }

    boolean pendingViewport() { return until != 0; }
    boolean usedViewport() { return spent; }
    void cancelViewport() { until = 0; }

    String consumeViewport(long now, int w, int h, int drawnW, int drawnH, long generation) {
        long end = until;
        until = 0;
        boolean pair = nativeViewport
                ? drawnW == width && drawnH == height && panel(w,h) && (w != width || h != height)
                : viewport && drawnW == 1440 && drawnH == 2560 &&
                    ((w == 1080 && h >= 2320 && h <= 2520) || (w == 1968 && h >= 1984 && h <= 2184));
        if (!pair || spent || end == 0 || now >= end || now < end - 10000 || generation <= 0) return null;
        spent = true;
        return "?live " + w + " " + h + " " + generation;
    }

    void configure(Map<String, String> env) {
        // Sampling alone never publishes a mode or redirects a resource.
        env.remove("POCKETNT_LAB_BOOT_PANEL");
        if (bootPanel(width, height)) env.put("POCKETNT_LAB_BOOT_PANEL", width + "x" + height);
        env.remove("POCKETNT_LAB_VIEWPORT");
        if (viewport) env.put("POCKETNT_LAB_VIEWPORT", "1");
        env.remove("POCKETNT_LAB_NATIVE_VIEWPORT");
        if (nativeViewport) env.put("POCKETNT_LAB_NATIVE_VIEWPORT", "1");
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
