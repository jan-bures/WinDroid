package run.w10m.app;

import java.nio.file.Files;
import java.nio.file.Path;
import java.util.HashMap;
import java.util.Map;

public final class LabUpgradeTest {
    static void check(boolean ok) { if (!ok) throw new AssertionError(); }

    public static void main(String[] args) throws Exception {
        Map<String, String> env = new HashMap<>();
        DisplaySession allowed = new DisplaySession(false, true, false, true);
        check(allowed.samples && allowed.canArm());
        DisplaySession once = new DisplaySession(false, true, true, true);
        once.configure(env);
        check("-1".equals(env.get("POCKETNT_TRIAL_STEP")) && !once.canArm());
        check(!new DisplaySession(false, true, true, false).trial);
        DisplaySession off = new DisplaySession(false, false, true, true);
        env.put("POCKETNT_LIVE_MODE_NOTIFY", "1");
        env.put("POCKETNT_RESOURCE_FALLBACK", "1");
        off.configure(env);
        check(env.isEmpty() && !off.canArm() && !off.trial);
        DisplaySession trace = new DisplaySession(true, false, false, true);
        trace.configure(env);
        check(env.size() == 1 && env.containsKey("POCKETNT_DISPLAY_PROBE") && !trace.canArm());
        once.configure(env);
        allowed.configure(env);
        check(!env.containsKey("POCKETNT_TRIAL_STEP") && env.size() == 2);

        // A synthetic private directory across two launches. No Android installation is simulated.
        Path dir = Files.createTempDirectory("lab-upgrade");
        Path files = Files.createDirectory(dir.resolve("windows"));
        Path part = Files.createDirectory(dir.resolve("windows.part"));
        Path sentinel = files.resolve("sentinel"), mark = files.resolve(".w10m-image");
        Path commit = part.resolve(".commit");
        try {
            check(GuestDrive.inspect(files.toFile(), part.toFile(), false) == GuestDrive.State.MISSING);
            Files.createFile(mark);
            Files.writeString(sentinel, "retained");
            for (int launch = 0; launch < 2; launch++) {
                check(GuestDrive.inspect(files.toFile(), part.toFile(), false) == GuestDrive.State.INSTALLED);
                check(Files.readString(sentinel).equals("retained"));
            }
            check(GuestDrive.inspect(files.toFile(), part.toFile(), true) == GuestDrive.State.INTERRUPTED);
            Files.createFile(commit);
            check(GuestDrive.inspect(files.toFile(), part.toFile(), false) == GuestDrive.State.INTERRUPTED);
        } finally {
            for (Path path : new Path[]{commit, mark, sentinel, part, files, dir}) Files.deleteIfExists(path);
        }
    }
}
