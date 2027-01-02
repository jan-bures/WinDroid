package run.w10m.app;

import android.database.Cursor;
import android.database.sqlite.SQLiteDatabase;
import java.io.File;
import java.io.IOException;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.List;

/** Local, read-only report of only the original docking packages, required VCLibs framework, and a Settings control. */
final class DockingReport {
    private static final String[] PATH = {
        "Data", "ProgramData", "Microsoft", "Windows", "AppRepository"
    };
    private static final String NAME = "StateRepository-Machine.srd";
    private static final long MAX_BYTES = 64L * 1024 * 1024;
    private static final String[] PREFIX = {
        "42EB8343-F0BF-4208-BCC6-52F5E308E81B_", "Windows.DockingController_",
        "2a4e62d8-8809-4787-89f8-69d0f01654fb_", "Microsoft.VCLibs.140.00_"
    };
    private static final String[] LABEL = {"Continuum host", "Native docking", "Settings control", "VCLibs dependency"};
    private static final String[] PUBLISHER = {"_8wekyb3d8bbwe", "_cw5n1h2txyewy", "_cw5n1h2txyewy", "_8wekyb3d8bbwe"};

    private static File child(File folder, String name) throws IOException {
        File[] entries = folder.listFiles(f -> f.getName().equalsIgnoreCase(name));
        if (entries == null || entries.length == 0) return null;
        if (entries.length != 1) throw new IOException("ambiguous path");
        return entries[0];
    }

    private static File checked(File root, File f) throws IOException {
        if (f == null) return null;
        File resolved = f.getCanonicalFile();
        if (!resolved.toPath().startsWith(root.toPath())) throw new IOException("outside guest drive");
        return resolved;
    }

    static String inspect(File drive, File cache) {
        Path tmp = null;
        try {
            File root = drive.getCanonicalFile(), dir = root;
            for (String part : PATH) {
                dir = checked(root, child(dir, part));
                if (dir == null || !dir.isDirectory()) return "Repository not found";
            }
            File original = checked(root, child(dir, NAME));
            if (original == null || !original.isFile()) return "Repository not found";
            List<File> source = new ArrayList<>();
            List<String> suffix = new ArrayList<>();
            List<Long> lengths = new ArrayList<>(), time = new ArrayList<>();
            long total = 0;
            for (String end : new String[] {"", "-wal", "-shm"}) {
                File f = checked(root, child(dir, original.getName() + end));
                if (f == null) continue;
                if (!f.isFile() || f.length() > MAX_BYTES - total) return "Repository exceeds diagnostic limit";
                total += f.length();
                source.add(f); suffix.add(end); lengths.add(f.length()); time.add(f.lastModified());
            }
            tmp = Files.createTempDirectory(cache.toPath(), "docking-report-");
            for (int i = 0; i < source.size(); i++) {
                Files.copy(source.get(i).toPath(), tmp.resolve(NAME + suffix.get(i)));
            }
            // Discard the copied snapshot if guest writes occurred while it was copied.
            for (int i = 0; i < source.size(); i++) {
                if (source.get(i).length() != lengths.get(i) || source.get(i).lastModified() != time.get(i))
                    return "Repository changed; turn off Windows and retry";
            }
            StringBuilder out = new StringBuilder();
            try (SQLiteDatabase db = SQLiteDatabase.openDatabase(tmp.resolve(NAME).toString(), null,
                    SQLiteDatabase.OPEN_READONLY | SQLiteDatabase.NO_LOCALIZED_COLLATORS)) {
                for (int i = 0; i < PREFIX.length; i++) {
                    out.append(LABEL[i]).append(":");
                    String sql = "SELECT p.PackageFullName,p.PackageType,p.SignatureOrigin," +
                        "u.DeploymentState,u.PackageStatus," +
                        "(SELECT count(*) FROM Application a WHERE a.Package=p._PackageID) " +
                        "FROM Package p LEFT JOIN PackageUser u ON u.Package=p._PackageID " +
                        "WHERE substr(lower(p.PackageFullName),1,length(?))=lower(?) " +
                        "AND substr(lower(p.PackageFullName),-length(?))=lower(?) " +
                        "ORDER BY p.PackageFullName,u.DeploymentState,u.PackageStatus LIMIT 32";
                    try (Cursor rows = db.rawQuery(sql,
                            new String[]{PREFIX[i], PREFIX[i], PUBLISHER[i], PUBLISHER[i]})) {
                        if (rows.getCount() == 0) out.append(" no package row");
                        while (rows.moveToNext()) {
                            String identity = rows.getString(0);
                            if (identity == null || !identity.matches("[A-Za-z0-9._-]{1,256}")) continue;
                            out.append("\n  ").append(identity).append("\n  type ")
                                .append(number(rows, 1)).append(", signature ").append(number(rows, 2))
                                .append(", deployment ").append(number(rows, 3))
                                .append(", status ").append(number(rows, 4))
                                .append(", apps ").append(number(rows, 5));
                        }
                    }
                    out.append("\n\n");
                }
            }
            return out.toString().trim();
        } catch (IOException | RuntimeException e) {
            // Do not display exception messages, paths, or arbitrary database content.
            return "Repository report unavailable (" + e.getClass().getSimpleName() + ")";
        } finally {
            if (tmp != null) {
                File[] files = tmp.toFile().listFiles();
                if (files != null) for (File file : files) file.delete();
                tmp.toFile().delete();
            }
        }
    }

    private static String number(Cursor row, int column) {
        return row.isNull(column) ? "-" : Long.toString(row.getLong(column));
    }
}
