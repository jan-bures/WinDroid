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

    /** Map the view-local touch into the actual guest frame, including last-pixel clamping. */
    public static int coordinate(float value, int viewSize, int frameSize) {
        if (viewSize <= 0 || frameSize <= 0) throw new IllegalArgumentException("Invalid display dimensions");
        return Math.max(0, Math.min(frameSize - 1, (int) ((double) value * frameSize / viewSize)));
    }
}
