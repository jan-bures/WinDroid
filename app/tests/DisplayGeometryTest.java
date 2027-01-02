package run.w10m.app;

import java.util.Arrays;

public final class DisplayGeometryTest {
    private static void fit(int vw, int vh, int fw, int fh, int w, int h) {
        int[] actual = DisplayGeometry.fit(vw, vh, fw, fh);
        if (!Arrays.equals(actual, new int[]{w, h})) throw new AssertionError(Arrays.toString(actual));
    }
    private static void equal(int actual, int expected) {
        if (actual != expected) throw new AssertionError(actual + " vs " + expected);
    }
    public static void main(String[] args) {
        DisplayGeometry.History history = new DisplayGeometry.History();
        for (int[] size : new int[][]{{1080,2520}, {1968,2184}, {1080,2520}}) {
            int[] child = DisplayGeometry.fit(size[0], size[1], 1440, 2560);
            for (int i=0; i<2; ++i)
                history.record(size[0], size[1], 0,0,0,0, child[0], child[1], 1440,2560,1);
        }
        history.record(1080,2520, 0,44,0,72, 1080,1920, 1440,2560,1);
        history.record(1080,2520, 0,0,0,0, 1080,1920, 0,0,0);
        String[] rows = history.report().split("\n");
        equal(rows.length, 4);
        if (!rows[0].equals(rows[2]) || !rows[1].equals("parent 1968 2184 content 0 0 1968 2184 child 1229 2184 proposed 1968 2184 drawn 1440 2560 1")
                || !rows[3].contains("content 0 44 1080 2404 child 1080 1920 proposed 1080 2404"))
            throw new AssertionError(history.report());
        for (int n=1; n<=20; ++n) history.record(n,500,0,0,0,0, n,500,1440,2560,1);
        equal(history.report().split("\n").length, 12);
        if (!history.report().contains("proposed 0 0")) throw new AssertionError();
        fit(1080, 2520, 1440, 2560, 1080, 1920); // cover screen, current supported guest
        fit(2160, 1856, 1440, 2560, 1044, 1856); // representative wide inner window
        for (int[] size : new int[][]{{1080,2520}, {1968,2184}, {1080,2520}}) {
            fit(size[0], size[1], size[0], size[1], size[0], size[1]);
            for (int edge : size) {
                equal(DisplayGeometry.coordinate(0, edge, edge), 0);
                equal(DisplayGeometry.coordinate(edge - 0.1f, edge, edge), edge - 1);
            }
        }
        fit(1080, 2520, 1080, 2520, 1080, 2520); // matching future guest mode
        fit(2160, 1856, 2160, 1856, 2160, 1856);
        fit(2520, 1080, 2560, 1440, 1920, 1080);
        fit(0, 100, 1440, 2560, 0, 0);
        equal(DisplayGeometry.coordinate(540, 1080, 1440), 720);
        equal(DisplayGeometry.coordinate(1920, 1920, 2560), 2559);
        equal(DisplayGeometry.coordinate(-0.2f, 1044, 1440), 0);
        equal(DisplayGeometry.coordinate(1080, 2160, 2160), 1080);
        equal(DisplayGeometry.coordinate(2160, 2160, 2160), 2159);
        System.out.println("Display geometry tests passed");
    }
}
