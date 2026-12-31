package run.w10m.app;

import java.util.regex.Matcher;
import java.util.regex.Pattern;

/** Copy only complete numerical samples from the bounded kernel log. */
final class DisplayReport {
    private static final Pattern SAMPLE = Pattern.compile(
        "^(?:<[0-9]+> )? *[0-9]{1,4}\\.[0-9]{3} \\[panel\\] " +
        "([0-9]{1,19} [0-9]{1,10} ([0-5]) ([a-z]+)((?: -?[0-9]{1,20}){1,5}))$", Pattern.MULTILINE);

    static String samples(String log) {
        StringBuilder out = new StringBuilder();
        StringBuilder focus = new StringBuilder();
        boolean trimmed = false, capped = false;
        Matcher match = SAMPLE.matcher(log);
        while (match.find()) {
            int fields;
            switch (match.group(3)) {
                case "setdevice": case "setconfig": case "manager": fields = 1; break;
                case "selector": case "watch": case "received": case "requery": fields = 2; break;
                case "termination": case "shellmode": case "enumerate": case "modes": fields = 3; break;
                case "retained": case "resumed": case "retreat": case "choices": case "attach": case "devmode": fields = 4; break;
                case "uixcaps": case "assetstat": case "asset": case "uixasset": case "resource": case "invalidate": case "rebind": fields = 4; break;
                case "viewport": case "candidate": case "other": case "release": case "opened": case "source":
                case "path": case "choice": case "output": case "bindmiss": fields = 5; break;
                case "live": case "commit": fields = 5; break;
                case "arm": case "rangefail": case "lookup": case "store": case "unknowninfo": case "config": fields = 2; break;
                case "range": case "panel": case "dpi": case "bound": case "enum": fields = 4; break;
                case "request": case "mark": case "copies": case "client": case "allocation": case "full": case "partial": fields = 5; break;
                default: continue;
            }
            if (match.group(4).trim().split(" ").length != fields) continue;
            // Keep late checks visible on the phone even when boot produced many lines.
            String event = match.group(3);
            boolean relevant = event.equals("viewport") || event.equals("retained")
                    || event.equals("retreat") || event.equals("resumed") || event.equals("candidate")
                    || event.equals("source") || event.equals("other") || event.equals("opened") || event.equals("release")
                    || event.equals("path") || event.equals("choice") || event.equals("output") || event.equals("bindmiss")
                    || event.equals("attach") || event.equals("choices") || event.equals("devmode") || event.equals("enumerate")
                    || event.equals("termination") || event.equals("selector")
                    || event.equals("uixcaps") || event.equals("shellmode") || event.equals("assetstat") || event.equals("asset") || event.equals("uixasset") || event.equals("resource") || event.equals("watch") || event.equals("received") || event.equals("requery")
                    || event.equals("modes") || event.equals("invalidate") || event.equals("rebind")
                    || event.equals("live") || event.equals("commit") || event.equals("arm") || event.equals("request") || event.equals("range") || event.equals("rangefail")
                    || event.equals("mark") || event.equals("copies") || event.equals("lookup")
                    || event.equals("store") || event.equals("setdevice") || event.equals("setconfig")
                    || event.equals("unknowninfo") || match.group(2).charAt(0) >= '4';
            if (relevant) {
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
        if (focus.length() == 0) return out.toString();
        return (trimmed ? "[earlier scale samples dropped]\n" : "")
                + "[recent scale and checkpoint samples]\n" + focus + "[other samples]\n" + out;
    }
}
