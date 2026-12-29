package run.w10m.app;

import java.io.*;
import java.nio.ByteBuffer;
import java.nio.charset.StandardCharsets;
import java.nio.file.Path;
import java.util.*;

/** Offline projection of services/catalog. No paths, URLs or permissions are resolved here. */
public final class LocalCatalog {
    private LocalCatalog() {}

    public static final class Entry {
        public final String id, title, version, architecture, sha256, dependencies;
        public final long size;
        private final List<String> requires;

        private Entry(String[] f) throws IOException {
            id = f[0];
            title = f[1];
            version = f[2];
            architecture = f[3];
            size = Long.parseLong(f[4]);
            sha256 = f[5];
            dependencies = f[6];
            requires = dependencies.equals("-") ? Collections.emptyList() : Arrays.asList(dependencies.split(",", -1));
            if (!id.matches("[A-Za-z0-9][A-Za-z0-9._-]{0,95}") || size < 1 || size > (2L << 30)
                    || !sha256.matches("[0-9a-f]{64}")) throw new IOException("Invalid catalog entry");
        }

        public PackageImport.Staged stage(InputStream input, String name, Path cache) throws IOException {
            return PackageImport.stageVerified(input, name, cache, size, sha256);
        }
    }

    public static List<Entry> read(InputStream input) throws IOException {
        ByteArrayOutputStream bytes = new ByteArrayOutputStream();
        byte[] buffer = new byte[8192];
        for (int n; (n = input.read(buffer)) != -1;) {
            if (bytes.size() + n > (1 << 20)) throw new IOException("Catalog too large");
            bytes.write(buffer, 0, n);
        }
        String data = StandardCharsets.UTF_8.newDecoder().decode(ByteBuffer.wrap(bytes.toByteArray())).toString();
        BufferedReader reader = new BufferedReader(new StringReader(data));
        if (!"WinDroid-Lab-1".equals(reader.readLine())) throw new IOException("Unknown catalog");
        List<Entry> entries = new ArrayList<>();
        Set<String> ids = new HashSet<>();
        for (String line; (line = reader.readLine()) != null;) {
            String[] fields = line.split("\t", 8);
            if (fields.length != 7 || entries.size() >= 4096) throw new IOException("Invalid catalog");
            for (String field : fields) {
                if (field.length() > 500 || field.trim().isEmpty()
                        || field.matches("(?s).*[\\p{Cc}\\p{Cf}\\p{Zl}\\p{Zp}].*"))
                    throw new IOException("Invalid catalog field");
            }
            Entry entry;
            try { entry = new Entry(fields); }
            catch (NumberFormatException e) { throw new IOException("Invalid size", e); }
            if (!ids.add(entry.id)) throw new IOException("Duplicate package");
            entries.add(entry);
        }
        if (entries.isEmpty()) throw new IOException("Empty catalog");
        // Topological order without recursion, even for a 4096-deep dependency chain.
        Map<String, List<Entry>> dependents = new HashMap<>();
        Map<String, Integer> pending = new HashMap<>();
        List<Entry> ordered = new ArrayList<>();
        for (Entry entry : entries) {
            Set<String> unique = new HashSet<>(entry.requires);
            if (unique.size() != entry.requires.size()) throw new IOException("Duplicate dependency");
            pending.put(entry.id, unique.size());
            if (unique.isEmpty()) ordered.add(entry);
            for (String dep : unique) {
                if (!ids.contains(dep)) throw new IOException("Unknown dependency");
                dependents.computeIfAbsent(dep, key -> new ArrayList<>()).add(entry);
            }
        }
        for (int i = 0; i < ordered.size(); i++) {
            String id = ordered.get(i).id;
            for (Entry next : dependents.getOrDefault(id, Collections.emptyList()))
                if (pending.merge(next.id, -1, Integer::sum) == 0) ordered.add(next);
        }
        if (ordered.size() != entries.size()) throw new IOException("Cyclic dependencies");
        return ordered;
    }

    /** IDs of just the selected package's prerequisites, in suggested import order. */
    public static List<String> prerequisites(List<Entry> ordered, Entry selected) {
        Set<String> needed = new HashSet<>(selected.requires);
        List<String> plan = new ArrayList<>();
        for (int i = ordered.size() - 1; i >= 0; i--) {
            Entry entry = ordered.get(i);
            if (needed.contains(entry.id)) {
                needed.addAll(entry.requires);
                plan.add(entry.id);
            }
        }
        Collections.reverse(plan);
        return plan;
    }
}
