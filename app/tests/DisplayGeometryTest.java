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
