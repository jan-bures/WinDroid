package run.w10m.app;

public class DisplayReportTest {
    public static void main(String[] args) throws Exception {
        // Delayed or duplicated session messages, crashes and ordinary exits must all boot at default.
        ScaleRestart lab = new ScaleRestart(false);
        if (lab.arm(true) || lab.end("x 1 scale=-1")) throw new AssertionError();
        for (String line : new String[]{"x 1", "x 0", "x 1 scale=-2", "x 1 scale=-1 ", "x 0 scale=-1"}) {
            ScaleRestart trial = new ScaleRestart(true);
            if (!trial.arm(true) || trial.end(line) || trial.end("x 1 scale=-1")) throw new AssertionError(line);
        }
        ScaleRestart trial = new ScaleRestart(true);
        if (!trial.arm(true) || !trial.end("x 1 scale=-1") || trial.end("x 1 scale=-1") || trial.arm(true))
            throw new AssertionError();
        ScaleRestart cancelled = new ScaleRestart(true);
        if (!cancelled.arm(true) || !cancelled.arm(false) || cancelled.end("x 1 scale=-1")) throw new AssertionError();
        if (new ScaleRestart(true).end("x 1 scale=-1")) throw new AssertionError();
        String prefix = "<77>   23.456 [panel] 23456 77 1 ";
        String changes = DisplayReport.samples(prefix + "arm 1 1\n" + prefix + "request -4 24 -1 0 0\n");
        if (!changes.contains("arm 1 1") || !changes.contains("request -4 24 -1 0 0")) throw new AssertionError();
        if (!DisplayReport.samples(prefix + "request -4 24 -1 0\n").isEmpty()) throw new AssertionError();
        String[] transition = {"sourcealloc 0 1968 2184 87", "sourcebind 0 1968 2184 1", "sourceflip 0 4294967295 1968 2184", "quicksetting 1 7 4 1", "quickstore 2 7 1 0", "tilegrid 1968 2184 12 2 6", "tilesetting 3 12 1 4", "uixnative 1080 2520 300 2", "uixsetting 1 1080 1 1", "kbasset 1 1440 2560 3 0", "damage 1 1080 2520 4294967295 4294967295", "shellcap 8 1440 257 1", "chromereg 4 1440 64", "chromemodule 1 2 0", "capcaller 8 3 2 1", "assetsection 1 0 134217728 2 0", "assetmap 1 0 0 2 0", "assetopen 1179785 1 96 128 0", "assetgate 7 1", "layoutselector 4 1968 1 1", "harderror 4032121176", "uixquery 8 0 0 1 0", "assetquery 1 0 480 800 3221225524", "uixcaps 8 1440 1968 2184", "uixcaps 10 2560 1968 2184","termination 5 800 3763685720", "selector 4 1", "shellmode 1968 2184 4", "shellmode 1968 2184 3", "assetstat 1 1 480 800", "viewport 1440 2560 1968 2184 2", "retained 1440 2560 1 2",
                "other 32 32 87 1 2", "opened 1440 2560 87 1 2", "release 1440 2560 87 1 2",
                "candidate 1 0 1 1 2", "source 1440 2560 1 1 3", "retreat 1440 2560 1 3", "resumed 1440 2560 1 3",
                "attach 1968 2184 2 1", "choice 1440 2560 87 1024 2", "choices 2 0 4 1",
                "devmode -1 1968 2184 2", "output -11 2032 1968 2184 2", "enumerate 1968 2184 2",
                "path 2 1968 2184 1968 2184", "bindmiss 1440 2560 87 2 2", "modecaller 1 1 2 11 2", "modeargs 1968 2184 1 1 2", "modescan 2 0 1080 2520 2", "devicequery -11 2032 2", "livegate 0 2 15254 1 1", "livegate 1 0 0 1 1", "live 1 1968 2184 2 77", "live 5 1440 2560 3 77", "resource 1 0 2 0", "uixasset 2 480 800 3221225524", "asset 1 1440 2560 0", "watch 0 1", "received 1 0", "invalidate 1968 2184 2 1",
                "requery 1 2", "modes 1968 2184 2", "rebind 1968 2184 7872 2", "commit 1968 2184 2 2 2"};
        for (String event : transition) {
            if (!DisplayReport.samples(prefix + event + "\n").contains(event)) throw new AssertionError(event);
            if (!DisplayReport.samples(prefix + event + " 1\n" + prefix + event + " private\n").isEmpty())
                throw new AssertionError(event);
        }
        for (String invalid : new String[]{"damage 0 1080 2520 0 0", "damage 17 1080 2520 1 1", "damage 1 3841 2520 0 0",
                "damage 1 1080 0 0 0", "damage 1 1080 2520 -1 0", "damage 1 1080 2520 4294967296 4294967296",
                "damage 1 1080 2520 3 2", "damage 1 1080 2520 2 99999999999999999999"})
            if (!DisplayReport.samples(prefix + invalid + "\n").isEmpty()) throw new AssertionError(invalid);
        String host = "   5.123 [panel] 5123 78 0 ";
        String external = host + "externalstate 127 4 1 1 2\n" + prefix + "externalpresent 1968 2184 4 1\n" + host + "externalinput 1 1 1\n";
        external += prefix + "extpaths 1 2 2 4\n" + prefix + "extquery -11 1 2032 2\n" +
            prefix + "extoutput 1 1968 2184 4\n" + prefix + "extenum 1 2 1968 2184\n";
        external += prefix + "extcall 2 2 4 15\n" + prefix + "extreject 4 2 1 4\n" + prefix + "extcallback 1 2 1 1\n";
        external += prefix + "extorigin 0 13 4 4104\n" + prefix + "extfault 2 3221226356 13 4 4104\n";
        external += host + "extattach 0 127 2 1\n" + prefix + "extarrival 1 3 1 3\n";
        external += host + "extnotify 3 1440 2560 2\n" + prefix + "extterminal 1 3 1 1\n" + prefix + "extgfx 0 1 1968 2184\n" + prefix + "extgfxresult 1 1 0 0\n" + prefix + "extowner 0 2 3 2\n";
        String docking = host + "dockmodule 4 2 0\n" + host + "dockspawn 1 1 0 0\n" + host + "dockspawn 1 2 0 123\n";
        String dockingReport = DisplayReport.samples(docking);
        if (!dockingReport.contains("dockmodule 4 2 0") || !dockingReport.contains("dockspawn 1 1 0 0") || !dockingReport.contains("dockspawn 1 2 0 123")) throw new AssertionError(dockingReport);
        for (String invalid : new String[]{host + "dockmodule 6 1 0", host + "dockmodule 1 3 0", host + "dockmodule 1 1 -1",
                host + "dockmodule 4 2 0 private", host + "dockspawn 3 1 0 0", host + "dockspawn 1 1 0 1",
                host + "dockspawn 1 2 1 123", host + "dockspawn 1 2 0 0", host + "dockspawn 1 2 0 4294967296"})
            if (!DisplayReport.samples(invalid + "\n").isEmpty()) throw new AssertionError(invalid);
        String diagnostic = prefix + "extpresententry 3 1 0 1\n" + prefix + "extmodeentry 1 1 0 1\n";
        String diagnosticReport = DisplayReport.samples(diagnostic);
        if (!diagnosticReport.contains("extpresententry 3 1 0 1") || !diagnosticReport.contains("extmodeentry 1 1 0 1"))
            throw new AssertionError(diagnosticReport);
        for (String invalid : new String[]{host + "extpresententry 3 1 0 1", prefix + "extpresententry 6 1 0 1",
                prefix + "extpresententry 3 4294967296 0 1", prefix + "extmodeentry 2 1 0 1", prefix + "extmodeentry 1 1 2 1"})
            if (!DisplayReport.samples(invalid + "\n").isEmpty()) throw new AssertionError(invalid);
        String externalReport = DisplayReport.samples(external);
        if (!externalReport.contains("externalstate 127 4 1 1 2") || !externalReport.contains("externalpresent 1968 2184 4 1") ||
            !externalReport.contains("externalinput 1 1 1") || !externalReport.contains("extpaths 1 2 2 4") ||
            !externalReport.contains("extquery -11 1 2032 2") || !externalReport.contains("extoutput 1 1968 2184 4") ||
            !externalReport.contains("extcall 2 2 4 15") || !externalReport.contains("extreject 4 2 1 4") ||
            !externalReport.contains("extorigin 0 13 4 4104") || !externalReport.contains("extfault 2 3221226356 13 4 4104") ||
            !externalReport.contains("extnotify 3 1440 2560 2") || !externalReport.contains("extterminal 1 3 1 1") ||
            !externalReport.contains("extgfx 0 1 1968 2184") || !externalReport.contains("extgfxresult 1 1 0 0") ||
            !externalReport.contains("extowner 0 2 3 2") || !externalReport.contains("extattach 0 127 2 1") || !externalReport.contains("extarrival 1 3 1 3") ||
            !externalReport.contains("extcallback 1 2 1 1") || !externalReport.contains("extenum 1 2 1968 2184")) throw new AssertionError(externalReport);
        for (String invalid : new String[]{prefix + "externalstate 127 4 1 1 2", host + "externalstate 128 4 1 1 2",
                host + "externalstate 127 4 1 2 2", host + "externalpresent 1968 2184 4 1",
                prefix + "externalpresent 1968 2184 0 1", prefix + "externalpresent 3841 2184 4 1",
                host + "extnotify 3 1968 2184 2", prefix + "extterminal 3 3 1 1", prefix + "extgfx 0 2 1968 2184",
                prefix + "extgfxresult 1 1 4294967296 0", prefix + "extowner 0 3 3 2", host + "extattach 0 125 2 1", prefix + "extattach 0 127 2 1", prefix + "extarrival 1 4 1 3",
                prefix + "extorigin 0 16 4 4104", prefix + "extfault 2 3221226356 13 4 32768",
                prefix + "extfault 1 1 13 4 4104", host + "extorigin 0 13 4 4104",
                prefix + "extcall 2 2 4 32", prefix + "extreject 6 2 2 4", prefix + "extcallback 1 2 2 1",
                prefix + "extcall 2 4294967296 4 15", host + "externalinput 0 1 1", host + "externalinput 1 11 1", host + "externalinput 1 1 1 private"})
            if (!DisplayReport.samples(invalid + "\n").isEmpty()) throw new AssertionError(invalid);
        String pnp = host + "extpnp 1 0 2 0\n" + host + "extpnp 6 2 0 4\n"
                + host + "extpnp 9 0 0 0\n" + prefix + "extpnp 8 1 1 4\n";
        String pnpReport = DisplayReport.samples(pnp);
        if (!pnpReport.contains("extpnp 1 0 2 0") || !pnpReport.contains("extpnp 6 2 0 4")
                || !pnpReport.contains("extpnp 9 0 0 0") || !pnpReport.contains("extpnp 8 1 1 4"))
            throw new AssertionError(pnpReport);
        for (String invalid : new String[]{host + "extpnp 0 1 1 4", host + "extpnp 1 0 3 0",
                host + "extpnp 6 0 0 4", host + "extpnp 6 2 2 4", host + "extpnp 8 2 1 1",
                host + "extpnp 9 0 65 0", host + "extpnp 9 1 0 0", host + "extpnp 6 2 0 4 private"})
            if (!DisplayReport.samples(invalid + "\n").isEmpty()) throw new AssertionError(invalid);
        String identity = host + "extidentity 1 1 1 1\n" + host + "extidentity 2 2 0 1\n"
                + prefix + "extidentity 3 1 1 1\n" + host + "extidentity 4 2 2 0\n" + prefix + "extidentity 5 1 1 1\n"
                + host + "extidentity 6 1 1 1\n" + prefix + "extidentity 6 0 0 1\n";
        String identityReport = DisplayReport.samples(identity);
        for (String valid : new String[]{"extidentity 1 1 1 1", "extidentity 2 2 0 1", "extidentity 3 1 1 1",
                "extidentity 4 2 2 0", "extidentity 5 1 1 1", "extidentity 6 1 1 1", "extidentity 6 0 0 1"})
            if (!identityReport.contains(valid)) throw new AssertionError(identityReport);
        for (String invalid : new String[]{host + "extidentity 0 1 1 1", host + "extidentity 7 1 1 1", host + "extidentity 6 1 0 1",
                host + "extidentity 1 1 0 1", host + "extidentity 2 1 2 1", host + "extidentity 3 2 0 0",
                host + "extidentity 4 1 0 1", host + "extidentity 5 3 1 1", host + "extidentity 5 0 0 1 private"})
            if (!DisplayReport.samples(invalid + "\n").isEmpty()) throw new AssertionError(invalid);
        String coldReport = DisplayReport.samples(host + "extcold 0 125 1 1\n" + host + "extcold 1 127 2 1\n");
        if (!coldReport.contains("extcold 0 125 1 1") || !coldReport.contains("extcold 1 127 2 1")) throw new AssertionError(coldReport);
        for (String invalid : new String[]{prefix + "extcold 1 127 2 1", host + "extcold 0 124 1 1", host + "extcold 1 125 2 1", host + "extcold 1 127 1 1", host + "extcold 1 127 2 1 private"})
            if (!DisplayReport.samples(invalid + "\n").isEmpty()) throw new AssertionError(invalid);
        String apiReport = DisplayReport.samples(prefix + "extapi 4 0 0 0\n" + prefix + "extapi 5 1 1 0\n" + prefix + "extapi 12 2 3 3221225474\n");
        for (String valid : new String[]{"extapi 4 0 0 0", "extapi 5 1 1 0", "extapi 12 2 3 3221225474"})
            if (!apiReport.contains(valid)) throw new AssertionError(apiReport);
        for (String invalid : new String[]{host + "extapi 4 0 0 0", prefix + "extapi 30 2 3 0", prefix + "extapi 4 1 3 0",
                prefix + "extapi 12 1 1 0", prefix + "extapi 4 1 4 0", prefix + "extapi 4 1 1 4294967296", prefix + "extapi 4 1 1 0 private"})
            if (!DisplayReport.samples(invalid + "\n").isEmpty()) throw new AssertionError(invalid);
        String noticeReport = DisplayReport.samples(host + "extnotice 1280 720 2 1\n" + host + "extnotice 1968 2184 2 0\n");
        if (!noticeReport.contains("extnotice 1280 720 2 1") || !noticeReport.contains("extnotice 1968 2184 2 0")) throw new AssertionError(noticeReport);
        for (String invalid : new String[]{prefix + "extnotice 1280 720 2 1", host + "extnotice 3841 720 2 1",
                host + "extnotice 1280 720 1 1", host + "extnotice 1280 720 2 2", host + "extnotice 1280 720 2 1 private"})
            if (!DisplayReport.samples(invalid + "\n").isEmpty()) throw new AssertionError(invalid);
        String dcReport = DisplayReport.samples(host + "extdc 1 1 1 0\n" + prefix + "extdc 2 1 8 1440\n" + host + "extdc 3 1 0 1\n" + prefix + "extviewmetric 1 2 0 400\n" + host + "extviewmetric 1 3 1 150\n" + prefix + "extviewmetric 2 3 2 0\n");
        for (String valid : new String[]{"extdc 1 1 1 0", "extdc 2 1 8 1440", "extdc 3 1 0 1", "extviewmetric 1 2 0 400", "extviewmetric 1 3 1 150", "extviewmetric 2 3 2 0"})
            if (!dcReport.contains(valid)) throw new AssertionError(dcReport);
        for (String invalid : new String[]{host + "extdc 1 4 1 0", host + "extdc 1 1 2 0", host + "extdc 2 1 9 1440", host + "extdc 2 1 8 3841",
                host + "extdc 3 1 1 1", host + "extdc 1 1 1 0 private", host + "extviewmetric 1 34 1 150", host + "extviewmetric 1 2 2 150",
                host + "extviewmetric 1 2 1 501", host + "extviewmetric 2 3 2 1", host + "extviewmetric 2 3 1 1 private"})
            if (!DisplayReport.samples(invalid + "\n").isEmpty()) throw new AssertionError(invalid);
        String dpiReport = DisplayReport.samples(host + "extdpi 0 0 384 384\n" + prefix + "extdpi 1 0 144 144\n" + host + "extdpi 2 0 0 0\n");
        for (String valid : new String[]{"extdpi 0 0 384 384", "extdpi 1 0 144 144", "extdpi 2 0 0 0"})
            if (!dpiReport.contains(valid)) throw new AssertionError(dpiReport);
        for (String invalid : new String[]{host + "extdpi 3 0 144 144", host + "extdpi 1 3 144 144",
                host + "extdpi 2 0 1 0", host + "extdpi 1 0 0 144", host + "extdpi 1 0 144 3841",
                host + "extdpi 1 0 144 144 private"})
            if (!DisplayReport.samples(invalid + "\n").isEmpty()) throw new AssertionError(invalid);
        String scan = host + "extscan 1 1 0 0\n" + host + "extscan 1 2 1 1\n"
                + prefix + "extscan 2 1 1 0\n" + host + "extscan 3 1 2 2\n" + host + "extscan 3 1 1 6\n"
                + prefix + "extscan 4 1 1 0\n" + host + "extscan 5 2 3 0\n"
                + prefix + "extscan 6 1 1 3221225485\n";
        String scanReport = DisplayReport.samples(scan);
        for (String valid : new String[]{"extscan 1 1 0 0", "extscan 1 2 1 1", "extscan 2 1 1 0",
                "extscan 3 1 2 2", "extscan 3 1 1 6", "extscan 4 1 1 0", "extscan 5 2 3 0", "extscan 6 1 1 3221225485"})
            if (!scanReport.contains(valid)) throw new AssertionError(scanReport);
        for (String invalid : new String[]{host + "extscan 1 0 0 1", host + "extscan 1 3 1 1",
                host + "extscan 2 0 1 0", host + "extscan 3 0 2 2", prefix + "extscan 3 1 1 7",
                prefix + "extscan 4 1 0 0", prefix + "extscan 4 1 1 4294967296",
                host + "extscan 5 1 3 0", host + "extscan 6 1 1 0", host + "extscan 7 1 1 1",
                host + "extscan 3 1 2 1 private"})
            if (!DisplayReport.samples(invalid + "\n").isEmpty()) throw new AssertionError(invalid);
        // A cold-docked boot can produce many metric queries after the rare graphics
        // events. Keep critical evidence even when both normal sections are full.
        String noisyMetrics = (prefix + "extidentity 1 1 1 1\n").repeat(900);
        String critical = DisplayReport.samples(noisyMetrics + scan
                + prefix + "extapi 4 0 0 0\n"
                + prefix + "sourcealloc 1 1280 720 87\n"
                + prefix + "sourcebind 1 1280 720 1\n"
                + prefix + "extcontent 1 1 0 0\n"
                + (prefix + "extapi 5 1 1 0\n").repeat(300)
                + prefix + "extapi 9 1 1 0\n"
                + host + "extcold 1 127 2 1\n"
                + noisyMetrics);
        for (String valid : new String[]{"[critical graphics samples by event]", "extscan 1 2 1 1",
                "extapi 4 0 0 0", "sourcealloc 1 1280 720 87", "sourcebind 1 1280 720 1",
                "extapi 9 1 1 0", "extcold 1 127 2 1", "extcontent 1 1 0 0", "[critical extapi middle samples dropped:"})
            if (!critical.contains(valid)) throw new AssertionError(valid);
        if (critical.length() > 40000) throw new AssertionError("unbounded graphics samples");
        for (String invalid : new String[]{host + "extcontent 1 1 0 0", prefix + "extcontent 0 1 0 0",
                prefix + "extcontent 1 2 0 0", prefix + "extcontent 1 1 2 0", prefix + "extcontent 1 1 0 2",
                prefix + "extcontent 1 1 0 0 private"})
            if (!DisplayReport.samples(invalid + "\n").isEmpty()) throw new AssertionError(invalid);
        String nav = DisplayReport.samples(noisyMetrics + host + "extnav 4 14 1 1\n" + prefix + "extnav 3 14 3 1\n"
                + host + "appwork 1 12 0 8 0\n" + host + "appframe 2 17 0 17 0\n" + noisyMetrics);
        for (String valid : new String[]{"extnav 4 14 1 1", "extnav 3 14 3 1", "appwork 1 12 0 8 0", "appframe 2 17 0 17 0"})
            if (!nav.contains(valid)) throw new AssertionError(valid);
        for (String invalid : new String[]{host + "extnav 4 0 1 1", host + "extnav 6 14 1 1", host + "extnav 4 513 1 1",
                prefix + "extnav 4 14 1 1", host + "extnav 3 14 3 1", host + "extnav 4 14 1 2",
                prefix + "appwork 1 12 0 8 0", host + "appwork 0 12 0 8 0", host + "appframe 2 17 -1 17 0"})
            if (!DisplayReport.samples(invalid + "\n").isEmpty()) throw new AssertionError(invalid);
        String work = host + "chromework 1 10 0 8 0\n" + host + "chromeframe 1 17 0 17 0\n" + prefix + "chrometex 1 1440 96 87 2\n";
        String workReport = DisplayReport.samples(work);
        if (!workReport.contains("chromework 1 10 0 8 0") || !workReport.contains("chromeframe 1 17 0 17 0")
                || !workReport.contains("chrometex 1 1440 96 87 2")) throw new AssertionError(workReport);
        for (String invalid : new String[]{prefix + "chromework 1 1 0 1 0", host + "chrometex 1 10 10 87 2",
                host + "chromework 0 1 0 1 0", host + "chromeframe 17 1 0 1 0", host + "chromework 1 -1 0 1 0",
                prefix + "chrometex 1 0 10 87 2", prefix + "chrometex 1 3841 10 87 2", prefix + "chrometex 1 10 10 -1 2",
                host + "chromeframe 1 99999999999999999999 0 1 0", host + "chromework 1 1 0 1 0 private"})
            if (!DisplayReport.samples(invalid + "\n").isEmpty()) throw new AssertionError(invalid);
        for (String invalid : new String[]{host + "sourcealloc 0 1968 2184 87", prefix + "sourcealloc 0 3841 2184 87",
                prefix + "sourcebind 4294967296 1968 2184 1", prefix + "sourceflip 0 -1 1968 2184",
                prefix + "sourceflip 0 1 0 2184", prefix + "sourcebind 0 1968 2184 99999999999999999999999"})
            if (!DisplayReport.samples(invalid + "\n").isEmpty()) throw new AssertionError(invalid);
        String sample = "full 1440 2560 5760 1 1";
        String line = prefix + sample + "\n";
        String bad = "private file\n" + prefix + "full 1 2 3 4\n" + prefix + "unknown 123\n"
            + prefix + sample + " private\n" + prefix + "manager 1 2\n";
        if (!DisplayReport.samples(bad).isEmpty()) throw new AssertionError();
        String actual = DisplayReport.samples(bad + prefix + "partial 1 2 3 4 0\n" + line);
        if (!actual.equals("23456 77 1 partial 1 2 3 4 0\n23456 77 1 " + sample + "\n")) throw new AssertionError(actual);
        String events = "   5.123 [panel] 5123 78 0 mark 2 1440 2560 400 1\n"
            + "   5.123 [panel] 5123 78 0 copies 2 77 1 17 98\n"
            + "   5.124 [panel] 5124 80 4 lookup 1 1\n"
            + "   5.125 [panel] 5125 81 5 setdevice 3221225474\n";
        String scale = "   5.126 [panel] 5126 80 4 range 32 -9 0 1\n"
            + "   5.127 [panel] 5127 81 5 rangefail 32 1\n";
        String result = DisplayReport.samples(line.repeat(1500) + scale);
        if (!result.contains("4 range 32 -9 0 1") || !result.contains("5 rangefail 32 1"))
            throw new AssertionError();
        if (!DisplayReport.samples(prefix + "range 32 -9 0\n" + prefix + "rangefail 32 1 private\n").isEmpty())
            throw new AssertionError();
        String report = DisplayReport.samples(line.repeat(1500) + events);
        if (!report.contains("copies 2 77 1 17 98") || !report.contains("4 lookup 1 1")
                || !report.contains("5 setdevice 3221225474") || report.indexOf("mark ") > report.indexOf("full "))
            throw new AssertionError();
        if (!DisplayReport.samples(events.repeat(400)).startsWith("[earlier scale samples dropped]"))
            throw new AssertionError();
        if (!DisplayReport.samples(prefix + "store 1 0 secret\n" + prefix + "copies 1 2 3 4\n").isEmpty())
            throw new AssertionError();
        if (!DisplayReport.samples(line.repeat(1500)).endsWith("[sample limit reached]\n")) throw new AssertionError();
        String loop = DisplayReport.samples(prefix + "shellmode 1968 2184 4\n" + prefix + "uixquery 8 1440 1 1 0\n"
                + (prefix + "harderror 4032121176\n").repeat(1500));
        if (!loop.contains("shellmode 1968 2184 4") || !loop.contains("uixquery 8 1440 1 1 0")) throw new AssertionError(loop);
        // A crash log can be much larger than the normal four-MB viewer tail.
        java.io.File file = java.io.File.createTempFile("display-report", ".log");
        try {
            try (java.io.OutputStream out = new java.io.BufferedOutputStream(new java.io.FileOutputStream(file))) {
                out.write((prefix + "shellmode 1968 2184 4\n" + prefix + "uixquery 8 0 0 1 0\n").getBytes(java.nio.charset.StandardCharsets.US_ASCII));
                byte[] noise = ("private trace " + "x".repeat(200) + "\n").repeat(1024).getBytes(java.nio.charset.StandardCharsets.US_ASCII);
                for (int i = 0; i < 170; i++) out.write(noise); // 37 MB, like the failed Mac boot
                out.write(("x".repeat(1024) + prefix + "uixquery 10 0 0 1 0\n" + prefix + "termination 5 800 3763685720\n" + prefix + "assetquery 1 0 480 800 3221225524").getBytes(java.nio.charset.StandardCharsets.US_ASCII));
            }
            String recovered = DisplayReport.samples(file);
            if (!recovered.contains("shellmode 1968 2184 4") || !recovered.contains("uixquery 8 0 0 1 0")
                    || !recovered.contains("termination 5 800 3763685720") || recovered.contains("private trace")
                    || recovered.contains("uixquery 10") || recovered.contains("assetquery")) throw new AssertionError(recovered);
            // Bound the file scan even for a sparse very large file; preserve head and tail.
            try (java.io.RandomAccessFile large = new java.io.RandomAccessFile(file, "rw")) {
                large.seek(90L * 1024 * 1024);
                large.write(("\n" + prefix + "assetquery 1 0 480 800 3221225524\n").getBytes(java.nio.charset.StandardCharsets.US_ASCII));
            }
            recovered = DisplayReport.samples(file);
            if (!recovered.startsWith("[log middle skipped]") || !recovered.contains("shellmode 1968 2184 4")
                    || !recovered.contains("assetquery 1 0 480 800 3221225524") || recovered.contains("private trace")) throw new AssertionError(recovered);
        } finally {
            java.nio.file.Files.deleteIfExists(file.toPath());
        }

    }
}
