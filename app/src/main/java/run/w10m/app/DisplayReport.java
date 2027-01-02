package run.w10m.app;

import java.io.File;
import java.io.IOException;
import java.io.RandomAccessFile;
import java.nio.charset.StandardCharsets;
import java.util.ArrayDeque;
import java.util.LinkedHashMap;
import java.util.Map;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

/** Copy only complete numerical samples from the bounded kernel log. */
final class DisplayReport {
    private static final Pattern SAMPLE = Pattern.compile(
        "^(?:<[0-9]+> )? *[0-9]{1,4}\\.[0-9]{3} \\[panel\\] " +
        "([0-9]{1,19} [0-9]{1,10} ([0-5]) ([a-z]+)((?: -?[0-9]{1,20}){1,5}))$", Pattern.MULTILINE);

    // A fatal guest exception can append tens of MB of syscall traces after the
    // first display events. Read the beginning as well as the end, not just the
    // ordinary log viewer's tail. Limit input, retained text, and individual lines.
    private static final long HEAD_BYTES = 64L * 1024 * 1024;
    private static final long TAIL_BYTES = 4L * 1024 * 1024;

    static String samples(File file) {
        Accumulator a = new Accumulator();
        boolean skipped = false;
        try (RandomAccessFile in = new RandomAccessFile(file, "r")) {
            long length = in.length();
            skipped = length > HEAD_BYTES + TAIL_BYTES;
            scan(in, skipped ? HEAD_BYTES : length, false, a);
            if (skipped) {
                in.seek(length - TAIL_BYTES);
                scan(in, length, true, a);
            }
        } catch (IOException ignored) { /* absent or rotated log */ }
        String result = a.result();
        return skipped ? "[log middle skipped]\n" + result : result;
    }

    private static void scan(RandomAccessFile in, long end, boolean discard, Accumulator a) throws IOException {
        byte[] chunk = new byte[8192], line = new byte[512];
        int used = 0;
        long remaining = end - in.getFilePointer();
        while (remaining > 0) {
            int n = in.read(chunk, 0, (int) Math.min(remaining, chunk.length));
            if (n <= 0) break;
            remaining -= n;
            for (int i = 0; i < n; i++) {
                byte b = chunk[i];
                if (b == '\n') {
                    if (!discard && used > 0) {
                        int size = used - (line[used - 1] == '\r' ? 1 : 0);
                        String value = new String(line, 0, size, StandardCharsets.US_ASCII);
                        if (value.contains("[panel]")) a.read(value);
                    }
                    discard = false;
                    used = 0;
                } else if (!discard) {
                    if (used == line.length) discard = true;
                    else line[used++] = b;
                }
            }
        }
        // Never mistake a truncated line at the snapshot or range boundary for a sample.
    }

    static String samples(String log) {
        Accumulator a = new Accumulator();
        a.read(log);
        return a.result();
    }

    // Preserve the first and most recent validated samples independently for each
    // graphics event type. A busy topology/metric trace must not hide a one-time
    // allocation, source binding or present during compositor startup.
    private static final class CriticalBucket {
        final int firstLimit, lastLimit;
        final ArrayDeque<String> first = new ArrayDeque<>(), last = new ArrayDeque<>();
        long dropped;
        CriticalBucket(String event) {
            boolean detailed = event.equals("extapi") || event.equals("extnav");
            firstLimit = detailed ? 96 : 24;
            lastLimit = detailed ? 48 : 16;
        }
        void add(String line) {
            if (first.size() < firstLimit) {
                first.addLast(line);
            } else {
                if (last.size() == lastLimit) {
                    last.removeFirst();
                    ++dropped;
                }
                last.addLast(line);
            }
        }
        void appendTo(StringBuilder result, String event) {
            for (String line : first) result.append(line).append('\n');
            if (dropped != 0) result.append("[critical ").append(event)
                    .append(" middle samples dropped: ").append(dropped).append("]\n");
            for (String line : last) result.append(line).append('\n');
        }
    }

    private static boolean criticalGraphics(String event) {
        switch (event) {
            case "extapi": case "extscan": case "extcold":
            case "extmodeentry": case "extgfx": case "extgfxresult":
            case "extowner": case "extpresententry": case "externalpresent": case "extcontent":
            case "sourcealloc": case "sourcebind": case "sourceflip": case "extterminal":
            case "extnav": case "appwork": case "appframe":
                return true;
            default: return false;
        }
    }

    private static final class Accumulator {
        final Map<String, CriticalBucket> graphics = new LinkedHashMap<>();
        final StringBuilder out = new StringBuilder();
        final StringBuilder focus = new StringBuilder();
        final StringBuilder startup = new StringBuilder();
        boolean trimmed = false, capped = false;

        void read(String log) {
            Matcher match = SAMPLE.matcher(log);
            while (match.find()) {
                int fields;
                switch (match.group(3)) {
                    case "harderror": case "setdevice": case "setconfig": case "manager": fields = 1; break;
                    case "assetgate": case "selector": case "watch": case "received": case "requery": fields = 2; break;
                    case "dockmodule": case "externalinput": case "chromereg": case "chromemodule": case "devicequery": case "termination": case "shellmode": case "enumerate": case "modes": fields = 3; break;
                    case "dockspawn": case "retained": case "resumed": case "retreat": case "choices": case "attach": case "devmode": fields = 4; break;
                    case "extdc": case "extviewmetric": case "extdpi": case "extscan": case "extidentity": case "extpnp": case "extnotify": case "extnotice": case "extapi": case "extcold": case "extterminal": case "extcontent": case "extnav": case "extpresententry": case "extmodeentry": case "extgfx": case "extgfxresult": case "extowner": case "extattach": case "extarrival": case "extorigin": case "extcall": case "extreject": case "extcallback": case "extpaths": case "extquery": case "extoutput": case "extenum": case "externalpresent": case "sourcealloc": case "sourcebind": case "sourceflip": case "quicksetting": case "quickstore": case "tilesetting": case "uixnative": case "uixsetting": case "shellcap": case "capcaller": case "layoutselector": case "uixcaps": case "assetstat": case "asset": case "uixasset": case "resource": case "invalidate": case "rebind": fields = 4; break;
                    case "tilegrid": case "assetsection": case "assetmap": case "assetopen": case "uixquery": case "kbasset": case "assetquery": case "viewport": case "candidate": case "other": case "release": case "opened": case "source":
                    case "path": case "choice": case "output": case "bindmiss": fields = 5; break;
                    case "extfault": case "modecaller": case "modeargs": case "modescan": case "livegate": case "live": case "commit": fields = 5; break;
                    case "arm": case "rangefail": case "lookup": case "store": case "unknowninfo": case "config": fields = 2; break;
                    case "range": case "panel": case "dpi": case "bound": case "enum": fields = 4; break;
                    case "externalstate": case "damage": case "request": case "mark": case "copies": case "client": case "allocation": case "full": case "partial":
                    case "chromework": case "chromeframe": case "chrometex": case "appwork": case "appframe": fields = 5; break;
                    default: continue;
                }
                String[] numbers = match.group(4).trim().split(" ");
                if (numbers.length != fields) continue;
                if (match.group(3).equals("sourcealloc") || match.group(3).equals("sourcebind") || match.group(3).equals("sourceflip")) {
                    if (!match.group(2).equals("1")) continue;
                    try {
                        boolean flip = match.group(3).equals("sourceflip");
                        long first = Long.parseLong(numbers[0]), w = Long.parseLong(numbers[flip ? 2 : 1]),
                                h = Long.parseLong(numbers[flip ? 3 : 2]);
                        long last = Long.parseLong(numbers[flip ? 1 : 3]);
                        if (first < 0 || first > 0xffffffffL || w < 1 || w > 3840 || h < 1 || h > 3840 ||
                                last < 0 || (!match.group(3).equals("sourcebind") && last > 0xffffffffL)) continue;
                    } catch (NumberFormatException invalid) { continue; }
                }
                if (match.group(3).equals("dockmodule") || match.group(3).equals("dockspawn")) {
                    try {
                        boolean spawn = match.group(3).equals("dockspawn");
                        long module = Long.parseLong(numbers[0]), stage = Long.parseLong(numbers[1]), status = Long.parseLong(numbers[2]);
                        if (module < 1 || module > (spawn ? 2 : 5) || stage < 1 || stage > 2 || status < 0 || status > 0xffffffffL) continue;
                        if (spawn) {
                            long child = Long.parseLong(numbers[3]);
                            if (stage == 1 ? child != 0 : (child < 1 || child > 0xffffffffL || status != 0)) continue;
                        }
                    } catch (NumberFormatException invalid) { continue; }
                }
                if (match.group(3).startsWith("ext") && !match.group(3).startsWith("external")) {
                    try {
                        long a = Long.parseLong(numbers[0]), b = Long.parseLong(numbers[1]),
                             c = Long.parseLong(numbers[2]), d = Long.parseLong(numbers[3]);
                        switch (match.group(3)) {
                            case "extnotify": if (!match.group(2).equals("0") || a < 0 || a > 32768 || b != 1440 || c != 2560 || d != 2) continue; break;
                            case "extnotice": if (!match.group(2).equals("0") || a < 1 || a > 3840 || b < 1 || b > 3840 || c != 2 || d < 0 || d > 1) continue; break;
                            case "extcold":
                                if (!match.group(2).equals("0") || a < 0 || a > 1 || b < 0 || b > 127 || c != a + 1 || d < 0 || d > 1 ||
                                        (a == 1 && (b != 127 || d != 1)) || (a == 0 && d == 1 && (b | 2) != 127)) continue;
                                break;
                            case "extapi":
                                if (!match.group(2).equals("1") || a < 1 || a > 29 || b < 0 || b > 2 || c < 0 || c > 3 || d < 0 || d > 0xffffffffL ||
                                        (c >= 2 && b != 2) || (b != 2 && (a < 4 || a > 9))) continue;
                                break;
                            case "extdc":
                                // Operation, exact fixed requested DC class, then bounded result.
                                if (a < 1 || a > 3 || b < 0 || b > 3) continue;
                                if (a == 1 && (c < 0 || c > 1 || d != 0)) continue;
                                if (a == 2 && ((c != 8 && c != 10 && c != 117 && c != 118) || d < 1 || d > 3840)) continue;
                                if (a == 3 && (c != 0 || d != 1)) continue;
                                break;
                            case "extviewmetric":
                                // Operation, bounded process-local thread slot, monitor class, actual result.
                                if (a < 1 || a > 2 || b < 1 || b > 33 || c < 0 || c > 2) continue;
                                if (a == 1 && (c == 2 ? d != 0 : d < 100 || d > 500)) continue;
                                if (a == 2 && (d < 0 || d > 1 || (c == 2 && d != 0))) continue;
                                break;
                            case "extdpi":
                                if (a < 0 || a > 2 || b < 0 || b > 2 || (a == 2 ? c != 0 || d != 0 : c < 1 || c > 3840 || d < 1 || d > 3840)) continue;
                                break;
                            case "extscan":
                                if (a == 1) {
                                    if (b < 0 || b > 2 || c < 0 || c > 1 || d < 0 || d > 2 || (b != 1 && c != 1)) continue;
                                } else if (a == 2) {
                                    if (b != 1 || c < 0 || c > 1 || d != 0) continue;
                                } else if (a == 3) {
                                    if (b < 0 || b > 2 || c < 0 || c > 2 || (b != 1 && c != 1) || d < 1 || d > 6) continue;
                                } else if (a == 4) {
                                    if (b != 1 || c != 1 || d < 0 || d > 0xffffffffL) continue;
                                } else if (a == 5) {
                                    if (b < 1 || b > 2 || c < 2 || c > 3 || (b == 1 && c == 3) || d < 0 || d > 0xffffffffL) continue;
                                } else if (a == 6) {
                                    if (b != 1 || c < 0 || c > 1 || d < 0 || d > 0xffffffffL || (c == 1 && d == 0)) continue;
                                } else continue;
                                break;
                            case "extidentity":
                                // Fixed API kind, requested source class, chosen source class, success.
                                if (a < 1 || a > 6 || b < 0 || b > 2 || c < 0 || c > 2 || d < 0 || d > 1 ||
                                        (d == 0 ? c != 2 : c == 2) ||
                                        (a == 1 && d == 1 && b != c) ||
                                        (a >= 4 && d == 1 && b != c)) continue;
                                break;
                            case "extpnp":
                                if (a == 1) { if (b < 0 || b > 2 || c < 0 || c > 2 || d != 0) continue; }
                                else if (a == 9) { if (b != 0 || c < 0 || c > 64 || d != 0) continue; }
                                else if (a >= 2 && a <= 8) {
                                    if (b < 1 || b > 2 || c < 0 || c > 1 || (d != 1 && d != 4) || (a >= 7 && d != 4)) continue;
                                } else continue;
                                break;
                            case "extnav":
                                if (a < 1 || a > 5 || b < 0 || b > 512 || c < 0 || c > 3 || d < 0 || d > 1 || (b == 0 && d != 0) ||
                                        (c == 1 && !match.group(2).equals("0")) || (c == 2 && !match.group(2).equals("2")) || (c == 3 && !match.group(2).equals("1"))) continue;
                                break;
                            case "extcontent": if (!match.group(2).equals("1") || a < 1 || a > 0xffffffffL || b < 0 || b > 1 || c < 0 || c > 1 || d < 0 || d > 1) continue; break;
                            case "extterminal": if (a < 0 || a > 2 || b < 0 || b > 64 || c < 0 || c > 64 || d < 0 || d > 2) continue; break;
                            case "extpresententry": if (!match.group(2).equals("1") || a < 1 || a > 5 || b < 0 || b > 0xffffffffL || c < 0 || c > 0xffffffffL || d < 0 || d > 1) continue; break;
                            case "extmodeentry": if (!match.group(2).equals("1") || a < 0 || a > 1 || b < 0 || b > 0xffffffffL || c < 0 || c > 1 || d < 0 || d > 1) continue; break;
                            case "extgfx": if (!match.group(2).equals("1") || a < 0 || a > 2 || (b != 0 && b != 1 && b != 0xffffffffL) || c < 1 || c > 3840 || d < 1 || d > 3840) continue; break;
                            case "extgfxresult": if (!match.group(2).equals("1") || a < 1 || a > 2 || b < 0 || b > 1 || c < 0 || c > 0xffffffffL || d != 0) continue; break;
                            case "extowner": if (a < 0 || a > 0xffffffffL || b < 0 || b > 2 || c < 0 || c > 3 || d < 0 || d > 4) continue; break;
                            case "extattach": if (!match.group(2).equals("0") || a < 0 || a > 4 || b < 0 || b > 127 || c < 1 || c > 2 || d < 0 || d > 1 || (a == 0 && (b != 127 || c != 2 || d != 1))) continue; break;
                            case "extarrival": if (a < 0 || a > 1 || b < 3 || b > 4 || c != b - 2 || d != 3) continue; break;
                            case "extorigin": if (!match.group(2).equals("1") || a < 0 || a > 2 || b < 0 || b > 15 || c < 0 || c > 15 || d < 0 || d > 32767) continue; break;
                            case "extfault": if (!match.group(2).equals("1") || a < 0 || a > 2 || b != 3221226356L || c < 0 || c > 15 || d < 0 || d > 15 || Long.parseLong(numbers[4]) < 0 || Long.parseLong(numbers[4]) > 32767) continue; break;
                            case "extcall": if (a < 0 || a > 0xffffffffL || b < 0 || b > 0xffffffffL || c < 0 || c > 0xffffffffL || d < 0 || d > 31) continue; break;
                            case "extreject": if (a < 1 || a > 5 || b < 0 || b > 0xffffffffL || c < 0 || c > 0xffffffffL || d < 0 || d > 0xffffffffL) continue; break;
                            case "extcallback": if (a < 0 || a > 1 || b != 2 || c < 0 || c > 1 || d < 0 || d > 1) continue; break;
                            case "extpaths": if (a < 0 || a > 1 || b < 0 || b > 31 || c != 2 || d != 4) continue; break;
                            case "extquery": if (a < -64 || a > 64 || b < -1 || b > 64 || c < 20 || c > 65536 || d != 2) continue; break;
                            case "extoutput": if (a < 0 || a > 1 || b < 1 || b > 3840 || c < 1 || c > 3840 || (d != 4 && d != 6)) continue; break;
                            case "extenum": if (a < 0 || a > 1 || b != 2 || c < 1 || c > 3840 || d < 1 || d > 3840) continue; break;
                            default: continue;
                        }
                    } catch (NumberFormatException invalid) { continue; }
                }
                if (match.group(3).startsWith("external")) {
                    try {
                        String event = match.group(3);
                        long a = Long.parseLong(numbers[0]), b = Long.parseLong(numbers[1]), c = Long.parseLong(numbers[2]);
                        if (event.equals("externalstate")) {
                            long confirmed = Long.parseLong(numbers[3]), count = Long.parseLong(numbers[4]);
                            if (!match.group(2).equals("0") || a < 0 || a > 127 || b < 0 || b > 0xffffffffL ||
                                c < 1 || confirmed < 0 || confirmed > c || count < 1 || count > 2) continue;
                        } else if (event.equals("externalpresent")) {
                            if (!match.group(2).equals("1") || a < 1 || a > 3840 || b < 1 || b > 3840 ||
                                c < 1 || c > 0xffffffffL || Long.parseLong(numbers[3]) < 1) continue;
                        } else if (!match.group(2).equals("0") || a != 1 || b < 0 || b > 10 || c < 1) continue;
                    } catch (NumberFormatException invalid) { continue; }
                }
                if (match.group(3).equals("damage")) {
                    try {
                        long checkpoint = Long.parseLong(numbers[0]), w = Long.parseLong(numbers[1]), h = Long.parseLong(numbers[2]);
                        long mask = Long.parseLong(numbers[3]), covered = Long.parseLong(numbers[4]);
                        if (checkpoint < 1 || checkpoint > 16 || w < 1 || w > 3840 || h < 1 || h > 3840 ||
                                mask < 0 || covered < 0 || mask > 0xffffffffL || covered > 0xffffffffL || (mask & covered) != mask) continue;
                    } catch (NumberFormatException invalid) { continue; }
                }
                if (match.group(3).equals("chromework") || match.group(3).equals("chromeframe") || match.group(3).equals("chrometex")
                        || match.group(3).equals("appwork") || match.group(3).equals("appframe")) {
                    try {
                        long checkpoint = Long.parseLong(numbers[0]);
                        boolean texture = match.group(3).equals("chrometex");
                        if (checkpoint < 1 || checkpoint > 16 || !match.group(2).equals(texture ? "1" : "0")) continue;
                        boolean invalid = false;
                        for (int i = 1; i < 5; ++i) {
                            long n = Long.parseLong(numbers[i]);
                            if (n < 0 || (texture && (i <= 2 ? n < 1 || n > 3840 : n > 0xffffffffL))) invalid = true;
                        }
                        if (invalid) continue;
                    } catch (NumberFormatException invalid) { continue; }
                }
                // Keep late checks visible on the phone even when boot produced many lines.
                String event = match.group(3);
                if (criticalGraphics(event)) {
                    graphics.computeIfAbsent(event, CriticalBucket::new).add(match.group(1));
                    continue;
                }
                boolean relevant = event.startsWith("ext") || event.equals("sourcealloc") || event.equals("sourcebind") || event.equals("sourceflip") || event.equals("chromework") || event.equals("chromeframe") || event.equals("chrometex") || event.equals("damage") || event.equals("shellcap") || event.equals("chromereg") || event.equals("chromemodule") || event.equals("modecaller") || event.equals("modeargs") || event.equals("modescan") || event.equals("devicequery") || event.equals("viewport") || event.equals("retained")
                        || event.equals("retreat") || event.equals("resumed") || event.equals("candidate")
                        || event.equals("source") || event.equals("other") || event.equals("opened") || event.equals("release")
                        || event.equals("path") || event.equals("choice") || event.equals("output") || event.equals("bindmiss")
                        || event.equals("attach") || event.equals("choices") || event.equals("devmode") || event.equals("enumerate")
                        || event.equals("termination") || event.equals("selector")
                        || event.equals("quicksetting") || event.equals("quickstore") || event.equals("tilegrid") || event.equals("tilesetting") || event.equals("uixcaps") || event.equals("uixquery") || event.equals("uixnative") || event.equals("uixsetting") || event.equals("kbasset") || event.equals("assetquery") || event.equals("shellmode") || event.equals("assetstat") || event.equals("asset") || event.equals("uixasset") || event.equals("resource") || event.equals("watch") || event.equals("received") || event.equals("requery")
                        || event.equals("modes") || event.equals("invalidate") || event.equals("rebind")
                        || event.equals("livegate") || event.equals("live") || event.equals("commit") || event.equals("arm") || event.equals("request") || event.equals("range") || event.equals("rangefail")
                        || event.equals("mark") || event.equals("copies") || event.equals("lookup")
                        || event.equals("store") || event.equals("setdevice") || event.equals("setconfig")
                        || event.equals("unknowninfo") || match.group(2).charAt(0) >= '4';
                boolean bootstrap = event.startsWith("dock") || event.startsWith("ext") || event.equals("sourcealloc") || event.equals("sourcebind") || event.equals("sourceflip") || event.equals("quicksetting") || event.equals("quickstore") || event.equals("tilegrid") || event.equals("tilesetting") || event.equals("shellmode") || event.equals("uixquery") || event.equals("uixcaps")
                        || event.equals("uixnative") || event.equals("uixsetting") || event.equals("kbasset") || event.equals("assetquery") || event.equals("assetstat") || event.equals("asset")
                        || event.equals("uixasset") || event.equals("resource") || event.equals("harderror") || event.equals("layoutselector")
                        || event.equals("assetopen") || event.equals("assetgate") || event.equals("capcaller")
                        || event.equals("assetsection") || event.equals("assetmap");
                // Preserve earliest resource/qualifier evidence while also retaining
                // recent events, including later repeated errors. Bound both sections.
                if (bootstrap && startup.length() + match.group(1).length() + 1 <= 6000) {
                    startup.append(match.group(1)).append('\n');
                    continue;
                }
                if (relevant || bootstrap) {
                    focus.append(match.group(1)).append('\n');
                    while (focus.length() > 12000) {
                        focus.delete(0, focus.indexOf("\n") + 1);
                        trimmed = true;
                    }
                    continue;
                }
                if (capped) continue;
                if (out.length() + match.group(1).length() + 1 > 19000) {
                    capped = true;
                    out.append("[sample limit reached]\n");
                    continue;
                }
                out.append(match.group(1)).append('\n');
            }
        }

        String result() {
            if (graphics.isEmpty() && startup.length() == 0 && focus.length() == 0) return out.toString();
            StringBuilder critical = new StringBuilder();
            if (!graphics.isEmpty()) {
                critical.append("[critical graphics samples by event]\n");
                graphics.forEach((event, bucket) -> bucket.appendTo(critical, event));
            }
            return (trimmed ? "[earlier scale samples dropped]\n" : "")
                    + critical
                    + (startup.length() == 0 ? "" : "[first display bootstrap samples]\n" + startup)
                    + "[recent scale and checkpoint samples]\n" + focus + "[other samples]\n" + out;
        }
    }
}
