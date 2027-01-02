package run.w10m.app;

/** Host presentation geometry. This deliberately does not choose a Windows display mode. */
public final class DisplayGeometry {
    private DisplayGeometry() {}

    /** Fill as much of the available view as possible without cropping or stretching the guest. */
    public static int[] fit(int availableWidth, int availableHeight, int frameWidth, int frameHeight) {
        if (availableWidth < 0 || availableHeight < 0 || frameWidth <= 0 || frameHeight <= 0) {
            throw new IllegalArgumentException("Invalid display dimensions");
        }
        if (availableWidth == 0 || availableHeight == 0) return new int[]{0, 0};
        double scale = Math.min((double) availableWidth / frameWidth, (double) availableHeight / frameHeight);
        return new int[]{Math.min(availableWidth, Math.max(1, (int) Math.round(frameWidth * scale))),
                Math.min(availableHeight, Math.max(1, (int) Math.round(frameHeight * scale)))};
    }

    /** Main thread only, scoped to one guest connection. A proposal never changes the panel. */
    public static final class History {
        private final java.util.ArrayDeque<String> rows = new java.util.ArrayDeque<>();

        public void record(int width, int height, int left, int top, int right, int bottom,
                           int childWidth, int childHeight, int drawnWidth, int drawnHeight, long generation) {
            if (left < 0 || top < 0 || right < 0 || bottom < 0 || width <= left || height <= top ||
                    width - left <= right || height - top <= bottom || childWidth <= 0 || childHeight <= 0 ||
                    drawnWidth <= 0 || drawnHeight <= 0 || generation <= 0) return;
            int w = width - left - right, h = height - top - bottom;
            boolean valid = w >= 200 && h >= 200 && w <= 3840 && h <= 3840;
            String row = "parent " + width + " " + height + " content " + left + " " + top + " " + w + " " + h
                    + " child " + childWidth + " " + childHeight + " proposed " + (valid ? w : 0) + " " + (valid ? h : 0)
                    + " drawn " + drawnWidth + " " + drawnHeight + " " + generation + "\n";
            if (row.equals(rows.peekLast())) return;
            if (rows.size() == 12) rows.removeFirst();
            rows.addLast(row);
        }

        public String report() { return String.join("", rows); }
    }

    /** Map the view-local touch into the actual guest frame, including last-pixel clamping. */
    public static int coordinate(float value, int viewSize, int frameSize) {
        if (viewSize <= 0 || frameSize <= 0) throw new IllegalArgumentException("Invalid display dimensions");
        return Math.max(0, Math.min(frameSize - 1, (int) ((double) value * frameSize / viewSize)));
    }
}
