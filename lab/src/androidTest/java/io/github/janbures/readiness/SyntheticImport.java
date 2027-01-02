package io.github.janbures.readiness;

import java.io.ByteArrayInputStream;
import java.io.ByteArrayOutputStream;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.security.MessageDigest;
import java.util.Locale;
import java.util.zip.ZipEntry;
import java.util.zip.ZipOutputStream;
import run.w10m.app.LocalCatalog;
import run.w10m.app.PackageImport;

final class SyntheticImport {
    static void check(Path cache) throws Exception {
        var out = new ByteArrayOutputStream();
        try (var zip = new ZipOutputStream(out)) {
            zip.putNextEntry(new ZipEntry("AppxManifest.xml"));
            zip.write(("<Package xmlns='urn:test'><Identity Name='Probe' Version='1.0.0.0' "
                + "ProcessorArchitecture='x64'/></Package>").getBytes(StandardCharsets.UTF_8));
            zip.putNextEntry(new ZipEntry("AppxBlockMap.xml"));
            zip.write("<BlockMap/>".getBytes(StandardCharsets.UTF_8));
        }
        byte[] bytes = out.toByteArray();
        StringBuilder hash = new StringBuilder();
        for (byte b : MessageDigest.getInstance("SHA-256").digest(bytes))
            hash.append(String.format(Locale.ROOT, "%02x", b & 255));
        String catalog = "WinDroid-Lab-1\nprobe\tProbe\t1.0.0.0\tx64\t" + bytes.length + "\t" + hash + "\t-\n";
        var entry = LocalCatalog.read(new ByteArrayInputStream(catalog.getBytes(StandardCharsets.UTF_8))).get(0);
        byte[] changed = bytes.clone();
        changed[10] ^= 1;
        try (var ignored = entry.stage(new ByteArrayInputStream(changed), "Probe.appx", cache)) {
            throw new AssertionError("Changed package accepted");
        } catch (PackageImport.Rejected e) {
            if (e.issue != PackageImport.Issue.DIGEST) throw e;
        }
        try (var stage = entry.stage(new ByteArrayInputStream(bytes), "Probe.appx", cache)) {
            if (!stage.sha256().equals(hash.toString()) || !stage.warnings().contains(PackageImport.Warning.X86_ONLY)
                    || !Files.isRegularFile(stage.file())) throw new AssertionError("Invalid preview");
        }
        try (var files = Files.list(cache)) {
            if (files.findAny().isPresent()) throw new AssertionError("Fixture cache not empty");
        }
    }
}
