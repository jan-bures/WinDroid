package run.w10m.app;

import java.nio.file.Path;

/** Invoked by services/catalog/test_import.py with a fresh mock drive. */
public class CatalogDownloadTest {
    public static void main(String[] args) throws Exception {
        Path root = Path.of(args[0]);
        try (var staged = CatalogDownload.stage(Integer.parseInt(args[1]), args[2], args[3],
                Long.parseLong(args[4]), args[5], root.resolve("cache"))) {
            System.out.println(staged.summary());
            PackageImport.place(staged, root.resolve("drive"));
        }
    }
}
