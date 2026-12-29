package run.w10m.app;

import java.io.*;
import java.nio.file.*;
import java.nio.charset.StandardCharsets;
import java.util.Arrays;

public class LocalCatalogTest {
    private static void check(boolean ok) { if (!ok) throw new AssertionError(); }

    private static void reject(byte[] input) throws Exception {
        try {
            LocalCatalog.read(new ByteArrayInputStream(input));
            throw new AssertionError("accepted invalid catalog");
        } catch (IOException expected) { }
    }

    public static void main(String[] args) throws Exception {
        Path root = Path.of(args[0]);
        Path index = root.resolve("catalog.tsv");
        String data = Files.readString(index);
        String row = data.lines().skip(1).findFirst().orElseThrow();
        for (String bad : new String[]{"", data + row, data.replace("Lab-1", "Lab-2"),
                data.replace("Sample", "Bad\u202ename"), data.replace("arm64", "\t"),
                data.replace("sample", "../bad"), data.replace("framework\n", "absent\n"),
                data.replaceFirst("[a-f0-9]{64}", "abcd"), data.replaceFirst("\\t[0-9]+\\t", "\t0\t")})
            reject(bad.getBytes(StandardCharsets.UTF_8));
        reject(new byte[]{(byte)0xff});
        reject(new byte[(1 << 20) + 1]);

        var entries = LocalCatalog.read(new ByteArrayInputStream(Files.readAllBytes(index)));
        check(entries.size() == 2);
        var selected = entries.get(1);
        check(selected.id.equals("sample") && selected.dependencies.equals("framework"));
        check(selected.title.equals("Sample 示例"));
        byte[] bytes = Files.readAllBytes(root.resolve("Sample.appx"));
        Path cache = root.resolve("cache");
        var changed = bytes.clone();
        changed[4] ^= 1;
        for (byte[] bad : new byte[][]{changed, Arrays.copyOf(bytes, bytes.length - 1),
                                      Arrays.copyOf(bytes, bytes.length + 1)}) {
            try (var stage = selected.stage(new ByteArrayInputStream(bad), "Sample.appx", cache)) {
                throw new AssertionError("accepted changed package");
            } catch (IOException expected) { }
            try (var files = Files.list(cache)) { check(files.count() == 0); }
        }
        try (var stage = selected.stage(new ByteArrayInputStream(bytes), "Sample.appx", cache)) {
            check(stage.summary().contains("Architecture: arm64"));
            check(Arrays.equals(bytes, Files.readAllBytes(PackageImport.place(stage, root.resolve("drive")))));
        }
    }
}
