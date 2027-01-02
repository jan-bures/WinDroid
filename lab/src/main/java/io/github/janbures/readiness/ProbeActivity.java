package io.github.janbures.readiness;

import android.app.Activity;
import android.os.Build;
import android.os.Bundle;
import android.os.Process;
import android.system.Os;
import android.system.OsConstants;
import android.widget.TextView;

public final class ProbeActivity extends Activity {
    public static final long RECOMMENDED = 5_000_000_000L;
    public String readings;
    public boolean candidate;

    @Override public void onCreate(Bundle state) {
        super.onCreate(state);
        long pages = Os.sysconf(OsConstants._SC_PAGESIZE);
        long free = getFilesDir().getUsableSpace();
        String machine = Os.uname().machine;
        String abi = Build.SUPPORTED_ABIS.length == 0 ? "unknown" : Build.SUPPORTED_ABIS[0];
        boolean arm = Process.is64Bit() && machine.equals("aarch64") && abi.equals("arm64-v8a");
        candidate = Build.VERSION.SDK_INT >= 31 && arm && pages == 4096 && free >= RECOMMENDED;
        readings = "API " + Build.VERSION.SDK_INT + "\nPrimary ABI " + abi + "\nKernel " + machine
            + "\n64-bit process " + Process.is64Bit() + "\nPage bytes " + pages + "\nFree bytes " + free;
        TextView report = new TextView(this);
        report.setPadding(48, 120, 48, 48);
        report.setTextSize(18);
        report.setText("WinDroid readiness\n\n" + readings + "\n\n"
            + (candidate ? "Candidate for further tests" : "Check ARM64, 4 KiB pages and 5 GB free")
            + "\n\nNo Windows image or guest session.");
        setContentView(report);
    }
}
