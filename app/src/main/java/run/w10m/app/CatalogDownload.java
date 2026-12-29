package run.w10m.app;

import java.io.IOException;
import java.net.HttpURLConnection;
import java.net.Proxy;
import java.net.URI;
import java.nio.file.Files;
import java.nio.file.Path;

/** Loopback transport only. The caller must pin the selected package from a trusted index. */
public final class CatalogDownload {
    private CatalogDownload() {}

    public static PackageImport.Staged stage(int port, String id, String filename, long size,
                                             String sha256, Path cache) throws IOException {
        PackageImport.packageName(filename);
        if (port < 1 || port > 65535 || !id.matches("[A-Za-z0-9][A-Za-z0-9._-]{0,95}")
                || size <= 0 || size > (2L << 30) || !sha256.matches("[0-9a-f]{64}"))
            throw new IOException("Invalid catalog selection");

        var url = URI.create("http://127.0.0.1:" + port + "/v1/packages/" + id).toURL();
        HttpURLConnection http = (HttpURLConnection) url.openConnection(Proxy.NO_PROXY);
        try {
            http.setInstanceFollowRedirects(false);
            http.setUseCaches(false);
            http.setConnectTimeout(5000);
            http.setReadTimeout(15000);
            http.setRequestProperty("Accept-Encoding", "identity");
            if (http.getResponseCode() != 200 || http.getContentLengthLong() != size
                    || http.getHeaderField("Transfer-Encoding") != null
                    || !sha256.equals(http.getHeaderField("X-Content-SHA256")))
                throw new IOException("Catalog response does not match selection");

            PackageImport.Staged staged = null;
            boolean verified = false;
            try {
                try (var input = http.getInputStream()) {
                    staged = PackageImport.stage(input, filename, cache);
                }
                if (!sha256.equals(staged.sha256()) || Files.size(staged.file()) != size)
                    throw new IOException("Package content does not match selection");
                verified = true;
                return staged;
            } finally {
                if (!verified && staged != null) staged.close();
            }
        } finally {
            http.disconnect();
        }
    }
}
