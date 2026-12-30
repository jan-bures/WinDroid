package run.w10m.app;

public class DisplayReportTest {
    public static void main(String[] args) {
        String prefix = "<77>   23.456 [panel] 23456 77 1 ";
        String sample = "full 1440 2560 5760 1 1";
        String line = prefix + sample + "\n";
        String bad = "private file\n" + prefix + "full 1 2 3 4\n" + prefix + "unknown 123\n"
            + prefix + sample + " private\n" + prefix + "manager 1 2\n";
        if (!DisplayReport.samples(bad).isEmpty()) throw new AssertionError();
        String actual = DisplayReport.samples(bad + prefix + "partial 1 2 3 4 0\n" + line);
        if (!actual.equals("23456 77 1 partial 1 2 3 4 0\n23456 77 1 " + sample + "\n")) throw new AssertionError(actual);
        String events = "   5.123 [panel] 5123 78 0 mark 2 1440 2560 400 1\n"
            + "   5.123 [panel] 5123 78 0 copies 2 77 1 17 98\n"
            + "   5.124 [panel] 5124 80 4 lookup 1 1\n"
            + "   5.125 [panel] 5125 81 5 setdevice 3221225474\n";
        String scale = "   5.126 [panel] 5126 80 4 range 32 -9 0 1\n"
            + "   5.127 [panel] 5127 81 5 rangefail 32 1\n";
        String result = DisplayReport.samples(line.repeat(1500) + scale);
        if (!result.contains("4 range 32 -9 0 1") || !result.contains("5 rangefail 32 1"))
            throw new AssertionError();
        if (!DisplayReport.samples(prefix + "range 32 -9 0\n" + prefix + "rangefail 32 1 private\n").isEmpty())
            throw new AssertionError();
        String report = DisplayReport.samples(line.repeat(1500) + events);
        if (!report.contains("copies 2 77 1 17 98") || !report.contains("4 lookup 1 1")
                || !report.contains("5 setdevice 3221225474") || report.indexOf("mark ") > report.indexOf("full "))
            throw new AssertionError();
        if (!DisplayReport.samples(events.repeat(400)).startsWith("[earlier scale samples dropped]"))
            throw new AssertionError();
        if (!DisplayReport.samples(prefix + "store 1 0 secret\n" + prefix + "copies 1 2 3 4\n").isEmpty())
            throw new AssertionError();
        if (!DisplayReport.samples(line.repeat(1500)).endsWith("[sample limit reached]\n")) throw new AssertionError();
    }
}
