package run.w10m.app;

import java.io.ByteArrayInputStream;
import java.io.ByteArrayOutputStream;
import java.nio.file.Files;
import java.security.MessageDigest;
import java.util.Arrays;
import java.util.Comparator;
import java.util.HexFormat;
import java.util.zip.ZipEntry;
import java.util.zip.ZipOutputStream;

/** Bounded host probe. All drive contents are disposable synthetic bytes. */
public final class ImportProfile {
    public static void main(String[] args) throws Exception {
        var bytes = new ByteArrayOutputStream();
        try (var zip = new ZipOutputStream(bytes)) {
            zip.setLevel(0);
            zip.putNextEntry(new ZipEntry("AppxManifest.xml"));
            zip.write("<Package><Identity Name='Probe' Version='1.0.0.0'/></Package>".getBytes(java.nio.charset.StandardCharsets.UTF_8));
            zip.putNextEntry(new ZipEntry("AppxBlockMap.xml"));
            zip.write(1);
            zip.putNextEntry(new ZipEntry("payload"));
            zip.write(new byte[4 << 20]);
        }
        byte[] data = bytes.toByteArray();
        String hash = HexFormat.of().formatHex(MessageDigest.getInstance("SHA-256").digest(data));
        var drive = Files.createTempDirectory("import-profile");
        try {
            var folder = Files.createDirectories(drive.resolve("Data/Users/Public/Downloads"));
            Files.createFile(folder.resolve("PROBE.APPX"));
            for (int i = 1; i < 250; i++) Files.createFile(folder.resolve("Probe (" + i + ").APPX"));
            long[] stage = new long[7], place = new long[7];
            for (int i = -2; i < stage.length; i++) {
                long start = System.nanoTime();
                try (var staged = PackageImport.stageVerified(new ByteArrayInputStream(data),
                        "Probe.appx", drive, data.length, hash)) {
                    long checked = System.nanoTime();
                    var target = PackageImport.place(staged, drive);
                    long moved = System.nanoTime();
                    if (!target.equals(folder.resolve("Probe (250).appx")) ||
                            !Arrays.equals(data, Files.readAllBytes(target)))
                        throw new AssertionError("Unexpected destination or bytes");
                    Files.delete(target);
                    if (i >= 0) {
                        stage[i] = checked - start;
                        place[i] = moved - checked;
                    }
                }
            }
            Arrays.sort(stage);
            Arrays.sort(place);
            System.out.printf("%s bytes=%d samples=7 conflicts=250 median_stage_us=%d median_place_us=%d%n",
                    System.getProperty("os.arch"), data.length, stage[3]/1000, place[3]/1000);
        } finally {
            try (var paths = Files.walk(drive)) {
                for (var path : paths.sorted(Comparator.reverseOrder()).toList()) Files.delete(path);
            }
        }
    }
}
