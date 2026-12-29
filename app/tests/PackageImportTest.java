package run.w10m.app;

import java.io.*;
import java.nio.file.*;
import java.util.zip.*;
import java.security.MessageDigest;
import java.util.HexFormat;

public class PackageImportTest {
    private static void check(boolean ok) { if (!ok) throw new AssertionError(); }
    private static byte[] zip(String manifest, String... extra) throws Exception {
        var out = new ByteArrayOutputStream();
        try (var zip = new ZipOutputStream(out)) {
            for (String entry : new String[]{manifest, "AppxBlockMap.xml"}) {
                zip.putNextEntry(new ZipEntry(entry));
                if (entry.equals(manifest)) {
                    String xml = entry.contains("Bundle") ? "<Bundle xmlns='urn:test'><Identity Name='Sample' Version='1.0.0.0'/><Packages><Package Architecture='arm' FileName='sample.appx'/></Packages></Bundle>" :
                        "<Package xmlns='urn:test'><Identity Name='Sample' Version='1.0.0.0' ProcessorArchitecture='arm64'/><Dependencies><TargetDeviceFamily Name='Windows.Mobile' MinVersion='10.0.15254.0'/><PackageDependency Name='Test.Framework' MinVersion='2.0.0.0'/></Dependencies></Package>";
                    zip.write(xml.getBytes(java.nio.charset.StandardCharsets.UTF_8));
                } else zip.write(1);
                zip.closeEntry();
            }
            for (String alias : extra) {
                zip.putNextEntry(new ZipEntry(alias));
                zip.write(1);
                zip.closeEntry();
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
            var warnings = new java.util.ArrayList<PackageImport.Warning>();
            String manifest = "<Package xmlns='urn:test'><Identity Name='X' Version='1' ProcessorArchitecture='x64'/>"
                + "<TargetDeviceFamily Name='Windows.Universal' MinVersion='10.0.19041.0'/></Package>";
            PackageImport.inspectManifest(new ByteArrayInputStream(manifest.getBytes()), false, warnings);
            check(warnings.equals(java.util.List.of(PackageImport.Warning.X86_ONLY, PackageImport.Warning.NEWER_BUILD)));
            warnings.clear();
            PackageImport.inspectManifest(new ByteArrayInputStream(manifest.replace("Universal","Desktop")
                .replace("x64","neutral").getBytes()), false, warnings);
            check(warnings.equals(java.util.List.of(PackageImport.Warning.OTHER_DEVICE_FAMILY)));
            warnings.clear();
            PackageImport.inspectManifest(new ByteArrayInputStream(manifest.replace("x64","arm").replace("</Package>",
                "<TargetDeviceFamily Name='Windows.Mobile' MinVersion='10.0.15254.1'/></Package>").getBytes()), false, warnings);
            check(warnings.isEmpty());
            var bytes = zip("AppxManifest.xml");
            for (String alias : new String[]{"APPXMANIFEST.XML", "appxblockmap.xml", "AppxMetadata\\AppxBundleManifest.xml"}) {
                boolean bundle = alias.contains("Bundle");
                String key = bundle ? "AppxMetadata/AppxBundleManifest.xml" : "AppxManifest.xml";
                try (var stage = PackageImport.stage(new ByteArrayInputStream(zip(key, alias)),
                        bundle ? "Game.appxbundle" : "Game.appx", cache)) {
                    throw new AssertionError("ambiguous metadata accepted");
                } catch (PackageImport.Rejected rejected) {
                    check(rejected.issue == PackageImport.Issue.AMBIGUOUS);
                }
                try (var files = Files.list(cache)) { check(files.count() == 0); }
            }
            for (int i = 0; i < 2; i++) try (var staged = PackageImport.stage(new ByteArrayInputStream(bytes), i == 0 ? "Game.appx" : "game.APPX", cache)) {
                check(staged.summary().contains("Architecture: arm64") && staged.summary().contains("Test.Framework · 2.0.0.0"));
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
            try {
                PackageImport.summarizeManifest(new ByteArrayInputStream("<!DOCTYPE Package [<!ENTITY x SYSTEM 'file:///does-not-exist'>]><Package><Identity Name='&x;' Version='1'/></Package>".getBytes()), false);
                throw new AssertionError("accepted external entity");
            } catch (IOException expected) {}
            try {
                PackageImport.summarizeManifest(new ByteArrayInputStream(new byte[1048577]), false);
                throw new AssertionError("accepted oversized manifest");
            } catch (IOException expected) {}
            String utf16 = "<Package><Identity Name='UTF16' Version='1.0'/></Package>";
            check(PackageImport.summarizeManifest(new ByteArrayInputStream(utf16.getBytes(java.nio.charset.StandardCharsets.UTF_16)), false).contains("UTF16"));
            try {
                PackageImport.summarizeManifest(new ByteArrayInputStream("<!DOCTYPE Package><Package/>".getBytes(java.nio.charset.StandardCharsets.UTF_16)), false);
                throw new AssertionError("accepted UTF-16 DTD");
            } catch (IOException expected) {}
            System.out.println("Import and metadata tests passed: intact copy/digest, collision, name/path, wrong type, broken ZIP, mismatched bundle, valid bundle, symlink rejection, manifest metadata, unsafe XML and size rejection");
        } finally {
            try (var walk = Files.walk(root)) { for (Path p : walk.sorted(java.util.Comparator.reverseOrder()).toList()) Files.deleteIfExists(p); }
        }
    }
}
