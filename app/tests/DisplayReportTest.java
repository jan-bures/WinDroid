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
        if (!DisplayReport.samples(line.repeat(1500)).endsWith("[sample limit reached]\n")) throw new AssertionError();
    }
}
