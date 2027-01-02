package run.w10m.app;

import java.io.File;

/** Existing pack and interrupted-update markers have the same meaning across APK upgrades. */
final class GuestDrive {
    enum State { MISSING, INTERRUPTED, INSTALLED }

    static State inspect(File files, File part, boolean setupInterrupted) {
        if (!new File(files, ".w10m-image").isFile()) return State.MISSING;
        if (setupInterrupted || new File(part, ".commit").isFile()) return State.INTERRUPTED;
        return State.INSTALLED;
    }
}
