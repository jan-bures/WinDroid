package run.w10m.app;

/** Belongs to one Android session link. No durable settings and no replay on a new link. */
final class ScaleRestart {
    private final boolean eligible;
    private boolean armed;
    private boolean ended;

    ScaleRestart(boolean eligible) { this.eligible = eligible; }

    synchronized boolean arm(boolean requested) {
        if (!eligible || ended) return false;
        armed = requested;
        return true;
    }

    synchronized boolean end(String message) {
        boolean use = eligible && armed && !ended && "x 1 scale=-1".equals(message);
        ended = true;
        armed = false;
        return use;
    }
}
