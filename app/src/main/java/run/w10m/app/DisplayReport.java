package run.w10m.app;

import java.util.regex.Matcher;
import java.util.regex.Pattern;

/** Copy only complete numerical samples from the bounded kernel log. */
final class DisplayReport {
    private static final Pattern SAMPLE = Pattern.compile(
        "^(?:<[0-9]+> )? *[0-9]{1,4}\\.[0-9]{3} \\[panel\\] " +
        "([0-9]{1,19} [0-9]{1,10} [0-3] ([a-z]+)((?: -?[0-9]{1,20}){1,5}))$", Pattern.MULTILINE);

    static String samples(String log) {
        StringBuilder out = new StringBuilder();
        Matcher match = SAMPLE.matcher(log);
        while (match.find()) {
            int fields;
            switch (match.group(2)) {
                case "manager": fields = 1; break;
                case "config": fields = 2; break;
                case "panel": case "dpi": case "bound": case "enum": fields = 4; break;
                case "client": case "allocation": case "full": case "partial": fields = 5; break;
                default: continue;
            }
            if (match.group(3).trim().split(" ").length != fields) continue;
            if (out.length() + match.group(1).length() + 1 > 32000) {
                out.append("[sample limit reached]\n");
                break;
            }
            out.append(match.group(1)).append('\n');
        }
        return out.toString();
    }
}
