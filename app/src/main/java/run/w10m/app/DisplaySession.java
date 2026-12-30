package run.w10m.app;

import java.util.Map;

/** Immutable guest launch settings. A switch changed during a boot cannot authorize that boot. */
public final class DisplaySession {
    public final boolean samples, range, trial;

    DisplaySession(boolean record, boolean range, boolean requested, boolean setupComplete) {
        this.samples = record || range;
        this.range = range;
        this.trial = requested && range && setupComplete;
    }

    boolean canArm() { return range && !trial; }

    void configure(Map<String, String> env) {
        // The raw-mode experiment belongs only to the explicit kernel test host.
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
