package run.w10m.app;

import java.io.*;
import java.nio.file.*;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;
import java.util.Locale;
import java.util.zip.ZipFile;

/** Stages a user-selected package intact. It never extracts, signs, or installs a package. */
public final class PackageImport {
    private static final long MAX_BYTES = 2L << 30;
    private static final long RESERVE = 256L << 20;

    private PackageImport() {}

    public static final class Staged implements AutoCloseable {
        private final Path file;
        private final String name, sha256;
        private Staged(Path file, String name, String sha256) { this.file = file; this.name = name; this.sha256 = sha256; }
        public Path file() { return file; }
        public String name() { return name; }
        public String sha256() { return sha256; }
        @Override public void close() throws IOException { Files.deleteIfExists(file); }
    }

    public static String packageName(String name) throws IOException {
        if (name == null || name.length() > 200 || name.chars().anyMatch(c -> c < 32 || "<>:\"/\\|?*".indexOf(c) >= 0))
            throw new IOException("Invalid package name");
        String lower = name.toLowerCase(Locale.ROOT);
        if (!lower.endsWith(".appx") && !lower.endsWith(".appxbundle") && !lower.endsWith(".msix") && !lower.endsWith(".msixbundle"))
            throw new IOException("Choose an AppX or MSIX package or bundle");
        if (lower.matches("(con|prn|aux|nul|com[0-9]|lpt[0-9])\\..*")) throw new IOException("Reserved package name");
        return name;
    }

    public static Staged stage(InputStream input, String name, Path cache) throws IOException {
        name = packageName(name);
        Path temporary = Files.createTempFile(cache, "wd-package-", ".part");
        boolean complete = false;
        try {
            MessageDigest hash;
            try { hash = MessageDigest.getInstance("SHA-256"); }
            catch (NoSuchAlgorithmException e) { throw new IOException(e); }
            long limit = Math.min(MAX_BYTES, Files.getFileStore(cache).getUsableSpace() - RESERVE);
            long total = 0;
            try (OutputStream out = Files.newOutputStream(temporary)) {
                byte[] buffer = new byte[128 * 1024];
                for (int n; (n = input.read(buffer)) != -1;) {
                    total += n;
                    if (total > limit) throw new IOException("Package is too large or storage is low");
                    out.write(buffer, 0, n);
                    hash.update(buffer, 0, n);
                }
            }
            String lower = name.toLowerCase(Locale.ROOT);
            String manifest = lower.endsWith("bundle") ? "AppxMetadata/AppxBundleManifest.xml" : "AppxManifest.xml";
            try (ZipFile zip = new ZipFile(temporary.toFile())) {
                var entry = zip.getEntry(manifest);
                if (entry == null || entry.isDirectory() || entry.getSize() <= 0 || zip.getEntry("AppxBlockMap.xml") == null)
                    throw new IOException("Not a recognized Windows package");
            }
            complete = true;
            return new Staged(temporary, name, hex(hash.digest()));
        } finally {
            if (!complete) Files.deleteIfExists(temporary);
        }
    }

    private static String hex(byte[] bytes) {
        StringBuilder text = new StringBuilder(bytes.length * 2);
        for (byte b : bytes) text.append(Character.forDigit((b & 255) >>> 4, 16)).append(Character.forDigit(b & 15, 16));
        return text.toString();
    }

    // Run while Windows is off. Existing directories must be real directories, not guest links.
    public static Path place(Staged staged, Path drive) throws IOException {
        Path folder = drive.toRealPath();
        for (String part : new String[]{"Data", "Users", "Public", "Downloads"}) {
            Path match = null;
            try (var names = Files.newDirectoryStream(folder)) {
                for (Path child : names) if (child.getFileName().toString().equalsIgnoreCase(part)) {
                    if (match != null) throw new IOException("Ambiguous Windows folder");
                    match = child;
                }
            }
            if (match == null && part.equals("Downloads")) match = Files.createDirectory(folder.resolve(part));
            if (match == null || !Files.isDirectory(match, LinkOption.NOFOLLOW_LINKS)) throw new IOException("Windows Downloads is unavailable");
            folder = match;
        }
        String name = packageName(staged.name());
        int dot = name.lastIndexOf('.');
        for (int i = 0; i < 1000; i++) {
            String candidate = i == 0 ? name : name.substring(0, dot) + " (" + i + ")" + name.substring(dot);
            boolean taken = false;
            try (var names = Files.newDirectoryStream(folder)) {
                for (Path child : names) if (child.getFileName().toString().equalsIgnoreCase(candidate)) { taken = true; break; }
            }
            if (taken) continue;
            try { return Files.move(staged.file(), folder.resolve(candidate)); }
            catch (FileAlreadyExistsException ignored) { /* Another import won the name. */ }
        }
        throw new IOException("Too many copies of this package");
    }
}
