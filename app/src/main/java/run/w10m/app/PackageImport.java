package run.w10m.app;

import java.io.*;
import java.nio.file.*;
import java.nio.ByteBuffer;
import java.nio.charset.Charset;
import java.nio.charset.CodingErrorAction;
import java.nio.charset.StandardCharsets;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;
import java.util.Locale;
import java.util.ArrayList;
import java.util.List;
import javax.xml.parsers.DocumentBuilderFactory;
import org.w3c.dom.Element;
import org.w3c.dom.NodeList;
import java.util.zip.ZipFile;

/** Stages a user-selected package intact. It never extracts, signs, or installs a package. */
public final class PackageImport {
    private static final long MAX_BYTES = 2L << 30;
    private static final long RESERVE = 256L << 20;

    private PackageImport() {}

    public enum Issue { SIZE, DIGEST, SPACE, AMBIGUOUS }

    public static final class Rejected extends IOException {
        public final Issue issue;
        private Rejected(Issue issue, String message) {
            super(message);
            this.issue = issue;
        }
    }

    public enum Warning { X86_ONLY, OTHER_DEVICE_FAMILY, NEWER_BUILD, BUNDLE }

    public static final class Staged implements AutoCloseable {
        private final Path file;
        private final String name, sha256, summary;
        private final List<Warning> warnings;
        private Staged(Path file, String name, String sha256, String summary, List<Warning> warnings) {
            this.file = file;
            this.name = name;
            this.sha256 = sha256;
            this.summary = summary;
            this.warnings = java.util.Collections.unmodifiableList(warnings);
        }
        public List<Warning> warnings() { return warnings; }
        public Path file() { return file; }
        public String name() { return name; }
        public String sha256() { return sha256; }
        public String summary() { return summary; }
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
        return stageVerified(input, name, cache, MAX_BYTES, null);
    }

    static Staged stageVerified(InputStream input, String name, Path cache, long size, String expected) throws IOException {
        name = packageName(name);
        Path temporary = Files.createTempFile(cache, "wd-package-", ".part");
        boolean complete = false;
        try {
            MessageDigest hash;
            try { hash = MessageDigest.getInstance("SHA-256"); }
            catch (NoSuchAlgorithmException e) { throw new IOException(e); }
            // Android 12 throws UnsupportedOperationException from Files.getFileStore.
            long limit = Math.min(Math.min(size, MAX_BYTES), cache.toFile().getUsableSpace() - RESERVE);
            if (limit <= 0 || (expected != null && size > limit))
                throw new Rejected(Issue.SPACE, "Not enough space for the package");
            long total = 0;
            try (OutputStream out = Files.newOutputStream(temporary)) {
                byte[] buffer = new byte[128 * 1024];
                for (int n; (n = input.read(buffer)) != -1;) {
                    total += n;
                    if (expected != null && total > size) throw new Rejected(Issue.SIZE, "Package exceeds catalog size");
                    if (total > MAX_BYTES) throw new IOException("Package exceeds 2 GiB");
                    if (total > limit) throw new Rejected(Issue.SPACE, "Not enough space for the package");
                    out.write(buffer, 0, n);
                    hash.update(buffer, 0, n);
                }
            }
            String digest = hex(hash.digest());
            if (expected != null && total != size) throw new Rejected(Issue.SIZE, "Package shorter than catalog size");
            if (expected != null && !expected.equals(digest)) throw new Rejected(Issue.DIGEST, "Package SHA-256 mismatch");
            String lower = name.toLowerCase(Locale.ROOT);
            String manifest = lower.endsWith("bundle") ? "AppxMetadata/AppxBundleManifest.xml" : "AppxManifest.xml";
            String summary;
            List<Warning> warnings = new ArrayList<>();
            try (ZipFile zip = new ZipFile(temporary.toFile())) {
                // Do not let ZIP entry order choose which metadata is shown for a Windows path.
                int manifests = 0, maps = 0;
                var entries = zip.entries();
                while (entries.hasMoreElements()) {
                    String path = entries.nextElement().getName().replace('\\', '/');
                    if (path.equalsIgnoreCase(manifest)) manifests++;
                    if (path.equalsIgnoreCase("AppxBlockMap.xml")) maps++;
                    if (manifests > 1 || maps > 1)
                        throw new Rejected(Issue.AMBIGUOUS, "Conflicting package metadata");
                }
                var entry = zip.getEntry(manifest);
                var map = zip.getEntry("AppxBlockMap.xml");
                if (entry == null || entry.isDirectory() || entry.getSize() <= 0 || entry.getSize() > (1 << 20) || map == null || map.isDirectory() || map.getSize() <= 0)
                    throw new IOException("Not a recognized Windows package");
                try (InputStream manifestIn = zip.getInputStream(entry)) {
                    summary = inspectManifest(manifestIn, lower.endsWith("bundle"), warnings);
                }
            }
            complete = true;
            return new Staged(temporary, name, digest, summary, warnings);
        } finally {
            if (!complete) Files.deleteIfExists(temporary);
        }
    }

    /** The manifest is untrusted metadata, not proof of authenticity or an installation decision. */
    static String summarizeManifest(InputStream stream, boolean bundle) throws IOException {
        return inspectManifest(stream, bundle, new ArrayList<>());
    }

    static String inspectManifest(InputStream stream, boolean bundle, List<Warning> warnings) throws IOException {
        final int max = 1 << 20;
        ByteArrayOutputStream data = new ByteArrayOutputStream();
        byte[] buffer = new byte[8192];
        for (int n; (n = stream.read(buffer)) != -1;) {
            if (data.size() + n > max) throw new IOException("Package manifest is too large");
            data.write(buffer, 0, n);
        }
        try {
            DocumentBuilderFactory factory = DocumentBuilderFactory.newInstance();
            factory.setNamespaceAware(true);
            // Android's XML implementation does not guarantee support for desktop JAXP feature flags.
            // Decode common XML encodings ourselves and reject declarations before giving the parser a Reader.
            byte[] raw = data.toByteArray();
            Charset encoding = StandardCharsets.UTF_8;
            if (raw.length >= 2) {
                int a = raw[0] & 255, b = raw[1] & 255;
                if (a == 255 && b == 254 || a == '<' && b == 0) encoding = StandardCharsets.UTF_16LE;
                if (a == 254 && b == 255 || a == 0 && b == '<') encoding = StandardCharsets.UTF_16BE;
            }
            String xml = encoding.newDecoder().onMalformedInput(CodingErrorAction.REPORT)
                .onUnmappableCharacter(CodingErrorAction.REPORT).decode(ByteBuffer.wrap(raw)).toString();
            if (xml.startsWith("\uFEFF")) xml = xml.substring(1);
            if (xml.contains("<!DOCTYPE") || xml.indexOf('\0') >= 0) throw new IOException("Package manifest contains an unsupported declaration or encoding");
            var builder = factory.newDocumentBuilder();
            builder.setEntityResolver((publicId, systemId) -> { throw new org.xml.sax.SAXException("External entities are not permitted"); });
            builder.setErrorHandler(new org.xml.sax.helpers.DefaultHandler() {
                @Override public void error(org.xml.sax.SAXParseException e) throws org.xml.sax.SAXException { throw e; }
                @Override public void fatalError(org.xml.sax.SAXParseException e) throws org.xml.sax.SAXException { throw e; }
            });
            Element root = builder.parse(new org.xml.sax.InputSource(new StringReader(xml))).getDocumentElement();
            if (!(bundle ? "Bundle" : "Package").equals(root.getLocalName())) throw new IOException("Unexpected package manifest root");
            NodeList ids = root.getElementsByTagNameNS("*", "Identity");
            if (ids.getLength() != 1) throw new IOException("Package identity is missing or ambiguous");
            Element id = (Element) ids.item(0);
            if (id.getAttribute("Name").trim().isEmpty() || id.getAttribute("Version").trim().isEmpty()) throw new IOException("Package identity is incomplete");
            if (bundle) warnings.add(Warning.BUNDLE);
            else checkTarget(root, id, warnings);
            List<String> lines = new ArrayList<>();
            lines.add("Identity: " + shortValue(id.getAttribute("Name")) + " " + shortValue(id.getAttribute("Version")));
            if (!bundle) lines.add("Architecture: " + shortValue(id.getAttribute("ProcessorArchitecture")));
            appendEntries(lines, root, "TargetDeviceFamily", "Target", "Name", "MinVersion");
            appendEntries(lines, root, "PackageDependency", "Dependency", "Name", "MinVersion");
            if (bundle) appendEntries(lines, root, "Package", "Bundle member", "Architecture", "FileName");
            return String.join("\n", lines);
        } catch (IOException e) { throw e; }
        catch (Exception e) { throw new IOException("Package manifest could not be read safely", e); }
    }

    // Advisory only. Compare major/minor/build, since the image revision is unknown.
    private static void checkTarget(Element root, Element id, List<Warning> warnings) {
        String cpu = id.getAttribute("ProcessorArchitecture").toLowerCase(Locale.ROOT);
        if (cpu.equals("x86") || cpu.equals("x64")) warnings.add(Warning.X86_ONLY);
        NodeList families = root.getElementsByTagNameNS("*", "TargetDeviceFamily");
        if (families.getLength() == 0) return;
        boolean mobile = false;
        for (int i = 0; i < families.getLength(); i++) {
            Element family = (Element) families.item(i);
            String name = family.getAttribute("Name");
            if (!name.equalsIgnoreCase("Windows.Mobile") && !name.equalsIgnoreCase("Windows.Universal")) continue;
            mobile = true;
            String min = family.getAttribute("MinVersion");
            if (!min.matches("[0-9]{1,5}(\\.[0-9]{1,5}){3}")) return;
            String[] version = min.split("\\.");
            int major = Integer.parseInt(version[0]);
            int minor = Integer.parseInt(version[1]);
            int build = Integer.parseInt(version[2]);
            if (major < 10 || (major == 10 && minor == 0 && build <= 15254)) return;
        }
        warnings.add(mobile ? Warning.NEWER_BUILD : Warning.OTHER_DEVICE_FAMILY);
    }

    private static String shortValue(String value) {
        if (value.isEmpty()) return "(not declared)";
        String safe = value.replaceAll("[\\p{Cntrl}\\p{Cf}]", " ");
        return safe.length() > 200 ? safe.substring(0, 200) + "…" : safe;
    }

    private static void appendEntries(List<String> lines, Element root, String tag, String prefix, String a, String b) {
        NodeList entries = root.getElementsByTagNameNS("*", tag);
        for (int i = 0; i < Math.min(20, entries.getLength()); i++) {
            Element entry = (Element) entries.item(i);
            lines.add(prefix + ": " + shortValue(entry.getAttribute(a)) + " · " + shortValue(entry.getAttribute(b)));
        }
        if (entries.getLength() > 20) lines.add(prefix + ": …");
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
        // Preserve the cheap no-conflict path. After repeated collisions, index only the
        // bounded set of possible names, even in a very large Downloads folder.
        java.util.Set<String> available = new java.util.TreeSet<>(String.CASE_INSENSITIVE_ORDER);
        String base = name.substring(0, dot), extension = name.substring(dot);
        for (int i = 0; i < 1000; i++) {
            String candidate = i == 0 ? name : base + " (" + i + ")" + extension;
            if (i == 4) {
                for (int n = i; n < 1000; n++) available.add(base + " (" + n + ")" + extension);
                try (var names = Files.newDirectoryStream(folder)) {
                    for (Path child : names) available.remove(child.getFileName().toString());
                }
            }
            if (i >= 4 && !available.contains(candidate)) continue;
            // Check again in case a file arrived since the scan.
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
