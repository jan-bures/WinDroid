package run.w10m.app;

import java.util.Map;

/** Immutable launch permissions and one foreground-only request for this connection. */
public final class DisplaySession {
    public final boolean samples, range, trial, viewport, nativeViewport, continuum, coldDock;
    final int width, height;
    private long until;
    private boolean spent;
    private boolean dockSpent;

    boolean canAttachDock() { return continuum && !coldDock && !dockSpent; }
    boolean consumeDock() {
        if (!canAttachDock()) return false;
        dockSpent = true;
        return true;
    }

    DisplaySession(boolean record, boolean range, boolean requested, boolean setupComplete) {
        this(record, range, requested, setupComplete, 1440, 2560);
    }

    static boolean panel(int w, int h) {
        return (w == 1968 && h == 2184) || (w == 1080 && h == 2520);
    }

    /** A cold start may choose a verified Fold geometry only on the opt-in ordinary full-window launch. */
    static boolean autoColdPanel(boolean enabled, boolean ready, boolean fullWindow, int w, int h) {
        return enabled && ready && fullWindow && panel(w, h);
    }

    static boolean controlPanel(int w, int h) { return w == 1080 && h == 1920; }

    static boolean bootPanel(int w, int h) { return panel(w, h) || controlPanel(w, h); }

    DisplaySession(boolean record, boolean range, boolean requested, boolean setupComplete, int w, int h) {
        this(record, range, requested, setupComplete, w, h, false);
    }

    DisplaySession(boolean record, boolean range, boolean requested, boolean setupComplete, int w, int h, boolean external) {
        this(record, range, requested, setupComplete, w, h, external, false);
    }

    DisplaySession(boolean record, boolean range, boolean requested, boolean setupComplete, int w, int h, boolean external, boolean cold) {
        continuum = external && record && !range && !requested && setupComplete && w == 1968 && h == 2184;
        coldDock = continuum && cold;
        boolean boot = !external && record && !range && !requested && setupComplete && bootPanel(w, h);
        width = boot ? w : 1440;
        height = boot ? h : 2560;
        this.samples = record || range;
        this.range = range;
        this.viewport = !boot && !continuum && !external && record && !range && !requested && setupComplete;
        this.nativeViewport = boot && panel(w, h);
        this.trial = requested && range && setupComplete;
    }

    boolean stopAfterExit() { return continuum || bootPanel(width, height); }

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


    /** A foreground-only debounce for the two verified native phone panels.
     * A stale link, a transient size, or leaving the foreground clears the
     * candidate. The existing matching-link orderly restart handles shutdown. */
    static final class AutoPanel<L> {
        static final long STABLE_MS = 1200;
        private L owner;
        private int width, height;
        private long since;
        boolean pending() { return owner != null; }
        void cancel() { owner = null; width = height = 0; since = 0; }
        boolean observe(L link, boolean eligible, int w, int h, int drawnW, int drawnH, long now) {
            if (!eligible || link == null || !panel(w,h) || !panel(drawnW,drawnH) ||
                    (w == drawnW && h == drawnH) || now < 0) {
                cancel();
                return false;
            }
            if (owner != link || width != w || height != h || now < since) {
                owner = link;
                width = w;
                height = h;
                since = now;
                return false;
            }
            if (now - since < STABLE_MS) return false;
            cancel();
            return true;
        }
    }

    // A generation is local to one kernel. Serialize detachment with delivery,
    // including the callback, so an old reader cannot reach the next surface.
    static final class Frames<L,F> {
        private volatile L owner;
        private volatile F latest;
        private F primary, secondary;
        private int selected;
        L owner() { return owner; }
        F latest() { return latest; }
        synchronized void attach(L link) {
            if (owner != null || link == null) throw new IllegalStateException();
            owner = link;
        }
        synchronized void detach() {
            owner = null;
            latest = primary = secondary = null;
            selected = 0;
        }
        synchronized boolean deliver(L sender, F frame, Runnable show) {
            return deliverOutput(sender, frame, 0, false, show);
        }
        synchronized boolean deliverOutput(L sender, F frame, int source, boolean preferExternal, Runnable show) {
            if (sender == null || owner != sender || source < 0 || source > 1 || frame == null || (source == 1 && !preferExternal)) return false;
            boolean first = latest == null;
            if (source == 0) primary = frame;
            else {
                // Switch to the actual desktop stream only when the first
                // presented external frame arrives, not on descriptor intent.
                if (secondary == null && preferExternal) selected = 1;
                secondary = frame;
            }
            if (selected == source) {
                latest = frame;
                show.run();
            }
            return first && latest != null;
        }
        synchronized boolean hasExternal() { return secondary != null; }
        synchronized boolean select(int source, java.util.function.Consumer<F> show) {
            if (source < 0 || source > 1) return false;
            F frame = source == 0 ? primary : secondary;
            if (owner == null || frame == null) return false;
            selected = source;
            latest = frame;
            show.accept(frame);
            return true;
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
        env.remove("POCKETNT_CONTINUUM_FRAME");
        env.remove("POCKETNT_CONTINUUM_COLD_DOCK");
        if (continuum) env.put("POCKETNT_CONTINUUM_FRAME", "1");
        if (coldDock) env.put("POCKETNT_CONTINUUM_COLD_DOCK", "1");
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
