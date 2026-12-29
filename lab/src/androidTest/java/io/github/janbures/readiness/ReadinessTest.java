package io.github.janbures.readiness;

import android.app.Instrumentation;
import android.content.Intent;
import android.util.Log;
import androidx.test.ext.junit.runners.AndroidJUnit4;
import androidx.test.platform.app.InstrumentationRegistry;
import java.nio.file.Files;
import org.junit.Test;
import org.junit.runner.RunWith;
import static org.junit.Assert.*;

@RunWith(AndroidJUnit4.class)
public class ReadinessTest {
    @Test public void deviceCandidate() {
        Instrumentation test = InstrumentationRegistry.getInstrumentation();
        Intent intent = new Intent(test.getTargetContext(), ProbeActivity.class)
            .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_CLEAR_TASK);
        ProbeActivity activity = (ProbeActivity) test.startActivitySync(intent);
        try {
            test.waitForIdleSync();
            Log.i("WinDroidProbe", activity.readings);
            assertTrue(activity.readings, activity.candidate);
        } finally {
            test.runOnMainSync(activity::finish);
        }
    }

    // Independent so an incompatible device can still validate safe host operations.
    @Test public void syntheticImport() throws Exception {
        var cache = InstrumentationRegistry.getInstrumentation().getTargetContext().getCacheDir();
        var dir = Files.createTempDirectory(cache.toPath(), "fixture-");
        try {
            SyntheticImport.check(dir);
        } finally {
            Files.delete(dir);
        }
    }
}
