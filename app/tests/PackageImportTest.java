package run.w10m.app;

import java.io.*;
import java.nio.file.*;
import java.util.zip.*;
import java.security.MessageDigest;
import java.util.HexFormat;

public class PackageImportTest {
    private static void check(boolean ok) { if (!ok) throw new AssertionError(); }
    private static byte[] zip(String manifest) throws Exception {
        var out = new ByteArrayOutputStream();
        try (var zip = new ZipOutputStream(out)) {
            for (String entry : new String[]{manifest, "AppxBlockMap.xml"}) {
                zip.putNextEntry(new ZipEntry(entry)); zip.write(1); zip.closeEntry();
            }
        }
        return out.toByteArray();
    }
    private static void rejects(byte[] content, String name, Path cache) throws Exception {
        try (var staged = PackageImport.stage(new ByteArrayInputStream(content), name, cache)) { throw new AssertionError("accepted " + name); }
        catch (IOException expected) { }
        try (var files = Files.list(cache)) { check(files.count() == 0); }
    }
    public static void main(String[] args) throws Exception {
        Path root = Files.createTempDirectory("wd-import-test"), cache = Files.createDirectory(root.resolve("cache"));
        Path drive = Files.createDirectory(root.resolve("drive"));
        try {
            Path downloads = Files.createDirectories(drive.resolve("data/users/public/downloads"));
            var bytes = zip("AppxManifest.xml");
            for (int i = 0; i < 2; i++) try (var staged = PackageImport.stage(new ByteArrayInputStream(bytes), i == 0 ? "Game.appx" : "game.APPX", cache)) {
                check(staged.sha256().equals(HexFormat.of().formatHex(MessageDigest.getInstance("SHA-256").digest(bytes))));
                Path file = PackageImport.place(staged, drive);
                check(file.getParent().equals(downloads)); check(java.util.Arrays.equals(bytes, Files.readAllBytes(file)));
                check(file.getFileName().toString().equals(i == 0 ? "Game.appx" : "game (1).APPX"));
            }
            rejects(bytes, "../Game.appx", cache); rejects(bytes, "CON.appx", cache);
            rejects(bytes, "Game.apk", cache); rejects(new byte[]{1,2,3}, "Game.appx", cache);
            rejects(bytes, "Game.appxbundle", cache);
            try (var staged = PackageImport.stage(new ByteArrayInputStream(zip("AppxMetadata/AppxBundleManifest.xml")), "Game.appxbundle", cache)) { check(Files.isRegularFile(PackageImport.place(staged, drive))); }
            Path linked = Files.createDirectory(root.resolve("linked"));
            Files.createDirectories(linked.resolve("Data/Users/Public"));
            Files.createSymbolicLink(linked.resolve("Data/Users/Public/Downloads"), downloads);
            try (var staged = PackageImport.stage(new ByteArrayInputStream(bytes), "Link.appx", cache)) {
                try { PackageImport.place(staged, linked); throw new AssertionError("followed symlink"); } catch (IOException expected) {}
            }
            System.out.println("8 import cases passed: intact copy/digest, collision, name/path, wrong type, broken ZIP, mismatched bundle, valid bundle, symlink rejection");
        } finally {
            try (var walk = Files.walk(root)) { for (Path p : walk.sorted(java.util.Comparator.reverseOrder()).toList()) Files.deleteIfExists(p); }
        }
    }
}
