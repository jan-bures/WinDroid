package run.w10m.app;

import java.io.File;
import java.io.IOException;
import java.io.RandomAccessFile;
import java.nio.charset.StandardCharsets;
import java.util.LinkedHashSet;
import java.util.Locale;
import java.util.Set;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

/** Fixed, local diagnostic: no raw event records, log lines, paths or user identifiers. */
final class DeploymentEvidence {
    private static final long HEAD = 4L * 1024 * 1024, TAIL = 2L * 1024 * 1024;
    private static final String[] LOG_PATH = {"Windows", "System32", "winevt", "Logs"};
    private static final String[] CHANNEL = {
        "Microsoft-Windows-AppXDeploymentServer%4Operational.evtx",
        "Microsoft-Windows-AppxPackaging%4Operational.evtx"
    };
    private static final String[] LABEL = {"AppX deployment events", "AppX packaging events"};
    private static final Pattern CODE = Pattern.compile("(?i)(?:\\bHRESULT|\\bhr|\\bextendederrorcode|\\berror(?: code)?)\\s*[:=]?\\s*(0x[0-9a-f]{8})(?![0-9a-f])");

    static String inspect(File drive, File current, File previous) {
        StringBuilder out = new StringBuilder();
        try {
            File root = drive.getCanonicalFile(), dir = root;
            for (String part : LOG_PATH) {
                dir = child(root, dir, part);
                if (dir == null || !dir.isDirectory()) { dir = null; break; }
            }
            for (int i = 0; i < CHANNEL.length; i++) {
                File f = dir == null ? null : child(root, dir, CHANNEL[i]);
                out.append(LABEL[i]).append(": ");
                if (f == null || !f.isFile()) out.append("not found");
                else out.append("present, ").append(f.length()).append(" bytes (not parsed)");
                out.append('\n');
            }
        } catch (IOException | RuntimeException ignored) {
            out.append("Event channel metadata unavailable\n");
        }
        out.append("Current kernel log: ").append(scan(current)).append('\n');
        out.append("Previous kernel log: ").append(scan(previous));
        return out.toString();
    }

    private static File child(File root, File dir, String name) throws IOException {
        File[] entries = dir.listFiles(f -> f.getName().equalsIgnoreCase(name));
        if (entries == null || entries.length == 0) return null;
        if (entries.length != 1) throw new IOException();
        File resolved = entries[0].getCanonicalFile();
        if (!resolved.toPath().startsWith(root.toPath())) throw new IOException();
        return resolved;
    }

    private static String scan(File file) {
        Counter counter = new Counter();
        try (RandomAccessFile in = new RandomAccessFile(file, "r")) {
            long length = in.length();
            boolean skipped = length > HEAD + TAIL;
            range(in, skipped ? HEAD : length, false, counter);
            if (skipped) {
                in.seek(length - TAIL);
                range(in, length, true, counter);
            }
            if (in.length() != length) return "changed while read";
            return counter.result() + (skipped ? " (middle skipped)" : "");
        } catch (IOException | RuntimeException ignored) { return "unavailable"; }
    }

    private static void range(RandomAccessFile in, long end, boolean discard, Counter counter) throws IOException {
        byte[] chunk = new byte[8192], line = new byte[4096];
        int used = 0;
        long remaining = end - in.getFilePointer();
        while (remaining > 0) {
            int n = in.read(chunk, 0, (int) Math.min(remaining, chunk.length));
            if (n <= 0) break;
            remaining -= n;
            for (int i = 0; i < n; i++) {
                byte b = chunk[i];
                if (b == '\n') {
                    if (!discard && used > 0) counter.read(new String(line, 0, used, StandardCharsets.US_ASCII));
                    discard = false;
                    used = 0;
                } else if (!discard) {
                    if (used == line.length) discard = true;
                    else line[used++] = b;
                }
            }
        }
    }

    static String sample(String lines) {
        Counter counter = new Counter();
        for (String line : lines.split("\n", -1)) if (line.length() <= 4096) counter.read(line);
        return counter.result();
    }

    private static final class Counter {
        int mentions;
        final Set<String> codes = new LinkedHashSet<>();
        void read(String line) {
            String lower = line.toLowerCase(Locale.ROOT);
            if (!lower.contains("dockingcontrollerhost") && !lower.contains("42eb8343-f0bf-4208-bcc6-52f5e308e81b")) return;
            mentions++;
            Matcher match = CODE.matcher(line);
            while (match.find() && codes.size() < 16) codes.add(match.group(1).toLowerCase(Locale.ROOT));
        }
        String result() { return mentions + " package-name lines; labeled codes " + (codes.isEmpty() ? "none" : String.join(", ", codes)); }
    }
}