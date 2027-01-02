package run.w10m.app;

import java.nio.file.Files;
import java.nio.file.Path;
import java.util.HashMap;
import java.util.Map;

public final class LabUpgradeTest {
    static void check(boolean ok) { if (!ok) throw new AssertionError(); }

    public static void main(String[] args) throws Exception {
        // All boots start at generation 1. Neither the generation nor the
        // dimensions can distinguish a queued Goodbye from a new stock frame.
        DisplaySession.Frames<Object,String> frames = new DisplaySession.Frames<>();
        Runnable stale = () -> { throw new AssertionError("old reader published"); };
        Object stock = new Object(), fold = new Object(), recovery = new Object();
        frames.attach(stock);
        check(frames.deliver(stock, "1440x2560/1", () -> {}));
        check(!frames.deliver(stock, "Goodbye", () -> {}));
        frames.detach();
        check(frames.latest() == null && !frames.deliver(stock, "late", stale));
        frames.attach(fold);
        check(frames.deliver(fold, "1968x2184/1", () -> {}));
        frames.detach();
        frames.attach(recovery);
        check(!frames.deliver(fold, "late", stale) && frames.latest() == null);
        check(frames.deliver(recovery, "1440x2560/1", () -> {}));
        check(!frames.deliver(stock, "Goodbye", stale) && frames.owner() == recovery);
        check(frames.latest().equals("1440x2560/1"));
        frames.detach();
        frames.attach(fold);
        java.util.List<String> output = new java.util.ArrayList<>();
        check(frames.deliverOutput(fold,"phone",0,true,() -> output.add("phone")));
        check(!frames.deliverOutput(fold,"unexpected",1,false,stale));
        check(!frames.hasExternal() && frames.latest().equals("phone"));
        check(!frames.deliverOutput(fold,"desktop",1,true,() -> output.add("desktop")));
        check(frames.hasExternal() && frames.latest().equals("desktop"));
        check(!frames.deliverOutput(fold,"phone2",0,true,stale));
        check(frames.latest().equals("desktop"));
        check(frames.select(0, output::add) && frames.latest().equals("phone2"));
        check(!frames.deliverOutput(fold,"desktop2",1,true,stale));
        check(frames.select(1, output::add) && frames.latest().equals("desktop2"));
        check(output.equals(java.util.Arrays.asList("phone","desktop","phone2","desktop2")));
        frames.detach();
        frames.attach(recovery);
        check(!frames.hasExternal() && !frames.select(1,output::add));
        check(!frames.deliverOutput(fold,"old desktop",1,true,stale));

        DisplaySession.PanelRestart<Object> resize = new DisplaySession.PanelRestart<>();
        check(!resize.arm(stock, 1229,2184,1440,2560));
        check(!resize.arm(stock, 1080,1920,1440,2560));
        check(DisplaySession.controlPanel(1080,1920) && !DisplaySession.panel(1080,1920));
        check(!resize.arm(stock, 1968,2184,1968,2184));
        check(!resize.arm(null, 1968,2184,1440,2560));
        check(resize.arm(stock,1968,2184,1440,2560));
        check(!resize.arm(stock,1080,2520,1440,2560));
        check(resize.consume(fold,true,true) == null && resize.pending());
        DisplaySession.PanelRestart.Target first = resize.consume(stock,true,true);
        check(first != null && first.width == 1968 && first.height == 2184 && !resize.pending());
        check(resize.consume(stock,true,true) == null);
        check(resize.arm(fold,1080,2520,1968,2184));
        check(resize.consume(fold,true,false) == null && !resize.pending());
        check(resize.arm(fold,1080,2520,1968,2184));
        check(resize.consume(fold,false,true) == null && !resize.pending());
        check(resize.arm(fold,1080,2520,1968,2184));
        resize.cancel();
        check(resize.consume(fold,true,true) == null && !resize.pending());
        check(resize.arm(fold,1080,2520,1968,2184));
        DisplaySession.PanelRestart.Target second = resize.consume(fold,true,true);
        check(second != null && second.width == 1080 && second.height == 2520);

        check(DisplaySession.autoColdPanel(true, true, true, 1968, 2184));
        check(DisplaySession.autoColdPanel(true, true, true, 1080, 2520));
        check(!DisplaySession.autoColdPanel(false, true, true, 1968, 2184));
        check(!DisplaySession.autoColdPanel(true, false, true, 1968, 2184));
        check(!DisplaySession.autoColdPanel(true, true, false, 1968, 2184));
        check(!DisplaySession.autoColdPanel(true, true, true, 1080, 1920));
        check(!DisplaySession.autoColdPanel(true, true, true, 1968, 2100));
        check(!DisplaySession.autoColdPanel(true, true, true, 1440, 2560));
        DisplaySession.AutoPanel<Object> automatic = new DisplaySession.AutoPanel<>();
        check(!automatic.observe(stock,true,1968,2184,1440,2560,0) && !automatic.pending()); // stock recovery
        check(!automatic.observe(fold,true,1080,2520,1968,2184,10) && automatic.pending());
        check(!automatic.observe(fold,true,1080,2520,1968,2184,1209));
        check(automatic.observe(fold,true,1080,2520,1968,2184,1210) && !automatic.pending());
        check(!automatic.observe(fold,true,1080,2520,1968,2184,1211));
        check(!automatic.observe(fold,true,1968,2184,1968,2184,1300) && !automatic.pending()); // folded back
        check(!automatic.observe(fold,true,1080,2520,1968,2184,1301));
        check(!automatic.observe(fold,true,1200,2184,1968,2184,1800) && !automatic.pending()); // transient size
        check(!automatic.observe(fold,true,1080,2520,1968,2184,1801));
        check(!automatic.observe(fold,false,1080,2520,1968,2184,3002) && !automatic.pending()); // background
        check(!automatic.observe(fold,true,1080,2520,1968,2184,3003));
        check(!automatic.observe(recovery,true,1080,2520,1968,2184,5000)); // new link, not stale
        check(!automatic.observe(recovery,true,1080,2520,1968,2184,6199));
        check(automatic.observe(recovery,true,1080,2520,1968,2184,6200));
        check(!automatic.observe(recovery,true,1968,2184,1080,2520,7000));
        automatic.cancel();
        check(!automatic.observe(recovery,true,1968,2184,1080,2520,9000));
        check(automatic.observe(recovery,true,1968,2184,1080,2520,10200));

        java.util.List<Integer> sent = new java.util.ArrayList<>();
        DisplaySession.KeySink sink = (code, down) -> sent.add(down ? code : -code);
        DisplaySession.GuestShortcut.START.send(sink);
        check(sent.equals(java.util.Arrays.asList(0x5B, -0x5B)));
        Map<String, String> env = new HashMap<>();
        for (int[] panel : new int[][]{{1968,2184},{1080,2520},{1080,1920}}) {
            int w = panel[0], h = panel[1];
            DisplaySession armed = new DisplaySession(true,false,false,true,w,h);
            armed.configure(env);
            check(armed.stopAfterExit() && armed.width == w && armed.height == h);
            boolean nativePanel = DisplaySession.panel(w,h);
            check(armed.nativeViewport == nativePanel && !armed.viewport && armed.armViewport(1) == nativePanel);
            armed.cancelViewport();
            check(armed.guestNavigation() == DisplaySession.panel(w,h));
            check((w + "x" + h).equals(env.get("POCKETNT_LAB_BOOT_PANEL")) && env.size() == (nativePanel ? 3 : 2));
            check(env.containsKey("POCKETNT_LAB_NATIVE_VIEWPORT") == nativePanel);
            for (DisplaySession reset : new DisplaySession[]{
                    new DisplaySession(true,false,false,true),
                    new DisplaySession(false,false,false,true,w,h),
                    new DisplaySession(true,true,false,true,w,h),
                    new DisplaySession(true,false,true,true,w,h),
                    new DisplaySession(true,false,false,false,w,h),
                    new DisplaySession(true,false,false,true,1229,2184),
                    new DisplaySession(true,false,false,true,h,w)}) {
                armed.configure(env);
                reset.configure(env);
                check(!reset.stopAfterExit() && !env.containsKey("POCKETNT_LAB_BOOT_PANEL") && reset.width == 1440 && reset.height == 2560);
                check(!reset.guestNavigation() && !reset.nativeViewport && !env.containsKey("POCKETNT_LAB_NATIVE_VIEWPORT"));
            }
        }
        DisplaySession continuum = new DisplaySession(true,false,false,true,1968,2184,true);
        continuum.configure(env);
        check(continuum.continuum && continuum.stopAfterExit() && continuum.width == 1440 && continuum.height == 2560);
        check("1".equals(env.get("POCKETNT_CONTINUUM_FRAME")) && env.containsKey("POCKETNT_DISPLAY_PROBE"));
        check(!continuum.nativeViewport && !continuum.viewport && !continuum.armViewport(100) && !continuum.guestNavigation());
        check(continuum.canAttachDock() && continuum.consumeDock() && !continuum.canAttachDock() && !continuum.consumeDock());
        check(!new DisplaySession(true,false,false,true).consumeDock());
        DisplaySession coldDock = new DisplaySession(true,false,false,true,1968,2184,true,true);
        coldDock.configure(env);
        check(coldDock.continuum && coldDock.coldDock && coldDock.stopAfterExit() && !coldDock.canAttachDock() && !coldDock.consumeDock());
        check("1".equals(env.get("POCKETNT_CONTINUUM_COLD_DOCK")) && "1".equals(env.get("POCKETNT_CONTINUUM_FRAME")));
        continuum.configure(env);
        check(!continuum.coldDock && !env.containsKey("POCKETNT_CONTINUUM_COLD_DOCK"));
        DisplaySession badCold = new DisplaySession(false,false,false,true,1968,2184,true,true);
        badCold.configure(env);
        check(!badCold.coldDock && !badCold.continuum && !env.containsKey("POCKETNT_CONTINUUM_COLD_DOCK"));
        for (DisplaySession rejected : new DisplaySession[]{
                new DisplaySession(true,false,false,true,1080,2520,true),
                new DisplaySession(true,true,false,true,1968,2184,true),
                new DisplaySession(true,false,false,false,1968,2184,true),
                new DisplaySession(false,false,false,true,1968,2184,true),
                new DisplaySession(true,false,true,true,1968,2184,true),
                new DisplaySession(true,false,false,true)}) {
            rejected.configure(env);
            check(!rejected.continuum && !rejected.consumeDock() && !env.containsKey("POCKETNT_CONTINUUM_FRAME"));
        }
        DisplaySession allowed = new DisplaySession(false, true, false, true);
        check(allowed.samples && allowed.canArm());
        DisplaySession once = new DisplaySession(false, true, true, true);
        once.configure(env);
        check("-1".equals(env.get("POCKETNT_TRIAL_STEP")) && !once.canArm());
        check(!new DisplaySession(false, true, true, false).trial);
        DisplaySession off = new DisplaySession(false, false, true, true);
        env.put("POCKETNT_LIVE_MODE_NOTIFY", "1");
        env.put("POCKETNT_RESOURCE_FALLBACK", "1");
        env.put("POCKETNT_LAB_VIEWPORT", "1");
        env.put("POCKETNT_LAB_NATIVE_VIEWPORT", "1");
        off.configure(env);
        check(env.isEmpty() && !off.canArm() && !off.trial);
        DisplaySession trace = new DisplaySession(true, false, false, true);
        trace.configure(env);
        check(env.size() == 2 && env.containsKey("POCKETNT_DISPLAY_PROBE") && !trace.canArm());
        check("1".equals(env.get("POCKETNT_LAB_VIEWPORT")));
        check(!off.armViewport(100) && !allowed.armViewport(100) && !once.armViewport(100));
        check(!new DisplaySession(true, false, false, false).armViewport(100));
        check(trace.consumeViewport(101,1968,2184,1440,2560,1) == null);
        check(trace.armViewport(100) && trace.consumeViewport(10100,1968,2184,1440,2560,1) == null);
        check(trace.armViewport(100) && trace.consumeViewport(101,1229,2184,1440,2560,1) == null);
        check(trace.armViewport(100) && trace.consumeViewport(101,1968,2184,1440,2560,0) == null);
        check(trace.armViewport(100) && trace.consumeViewport(101,1968,2184,1080,2520,1) == null);
        check(trace.armViewport(100));
        trace.cancelViewport();
        check(trace.consumeViewport(110,1968,2184,1440,2560,1) == null);
        check(trace.armViewport(100) && "?live 1968 2100 1".equals(trace.consumeViewport(110,1968,2100,1440,2560,1)));
        check(!trace.armViewport(120) && trace.consumeViewport(121,1968,2100,1440,2560,1) == null);
        DisplaySession cold = new DisplaySession(true, false, false, true);
        check(!cold.usedViewport() && !cold.pendingViewport());
        check(cold.armViewport(100) && "?live 1080 2520 1".equals(cold.consumeViewport(110,1080,2520,1440,2560,1)));
        for (int[] pair : new int[][]{{1968,2184,1080,2520},{1080,2520,1968,2184}}) {
            int w = pair[0], h = pair[1], tw = pair[2], th = pair[3];
            DisplaySession nativeView = new DisplaySession(true,false,false,true,w,h);
            check(nativeView.consumeViewport(101,tw,th,w,h,1) == null);
            check(nativeView.armViewport(100) && nativeView.consumeViewport(101,w,h,w,h,1) == null);
            check(nativeView.armViewport(100) && nativeView.consumeViewport(101,tw,th-1,w,h,1) == null);
            check(nativeView.armViewport(100) && nativeView.consumeViewport(101,tw,th,1440,2560,1) == null);
            check(nativeView.armViewport(100) && nativeView.consumeViewport(101,tw,th,w,h,0) == null);
            check(nativeView.armViewport(100) && nativeView.consumeViewport(10100,tw,th,w,h,1) == null);
            check(nativeView.armViewport(100) && ("?live "+tw+" "+th+" 1").equals(nativeView.consumeViewport(110,tw,th,w,h,1)));
            check(!nativeView.armViewport(120) && nativeView.usedViewport());
        }
        once.configure(env);
        allowed.configure(env);
        check(!env.containsKey("POCKETNT_TRIAL_STEP") && env.size() == 2);

        // A synthetic private directory across two launches. No Android installation is simulated.
        Path dir = Files.createTempDirectory("lab-upgrade");
        Path files = Files.createDirectory(dir.resolve("windows"));
        Path part = Files.createDirectory(dir.resolve("windows.part"));
        Path sentinel = files.resolve("sentinel"), mark = files.resolve(".w10m-image");
        Path commit = part.resolve(".commit");
        try {
            check(GuestDrive.inspect(files.toFile(), part.toFile(), false) == GuestDrive.State.MISSING);
            Files.createFile(mark);
            Files.writeString(sentinel, "retained");
            for (int launch = 0; launch < 2; launch++) {
                check(GuestDrive.inspect(files.toFile(), part.toFile(), false) == GuestDrive.State.INSTALLED);
                check(Files.readString(sentinel).equals("retained"));
            }
            check(GuestDrive.inspect(files.toFile(), part.toFile(), true) == GuestDrive.State.INTERRUPTED);
            Files.createFile(commit);
            check(GuestDrive.inspect(files.toFile(), part.toFile(), false) == GuestDrive.State.INTERRUPTED);
        } finally {
            for (Path path : new Path[]{commit, mark, sentinel, part, files, dir}) Files.deleteIfExists(path);
        }
    }
}
