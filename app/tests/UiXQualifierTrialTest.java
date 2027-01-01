package run.w10m.app;

import java.io.IOException;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.Arrays;

public final class UiXQualifierTrialTest {
    private static void check(boolean value) {
        if (!value) throw new AssertionError();
    }
    private interface IO { void run() throws IOException; }
    private static void refused(IO action) throws IOException {
        try { action.run(); throw new AssertionError("Unexpected patch success"); }
        catch (IOException expected) {}
    }
    public static void main(String[] args) throws Exception {
        byte[] source=new byte[32];
        source[12]=1; source[13]=2; source[14]=3; source[15]=4;
        byte[] changed=source.clone();
        changed[12]=5; changed[13]=6; changed[14]=7; changed[15]=8;
        UiXQualifierTrial.Spec spec=new UiXQualifierTrial.Spec(32,12,0x04030201,0x08070605,
            UiXQualifierTrial.digest(source),UiXQualifierTrial.digest(changed));
        check(Arrays.equals(changed,UiXQualifierTrial.transform(source,spec,true)));
        check(Arrays.equals(source,UiXQualifierTrial.transform(changed,spec,false)));
        check(source[12]==1);
        byte[] multi=changed.clone(); multi[24]=9;
        UiXQualifierTrial.Spec pair=new UiXQualifierTrial.Spec(32,new int[][] {{12,0x04030201,0x08070605},{24,0,9}},
            UiXQualifierTrial.digest(source),UiXQualifierTrial.digest(multi));
        check(Arrays.equals(multi,UiXQualifierTrial.transform(source,pair,true)));
        check(Arrays.equals(source,UiXQualifierTrial.transform(multi,pair,false)));
        byte[] unknown=source.clone(); unknown[0]=1;
        refused(()->UiXQualifierTrial.transform(unknown,spec,true));
        Path dir=Files.createTempDirectory("uix-display-test");
        Path target=dir.resolve("fixture.dll"), backup=dir.resolve("fixture.original");
        Path chrome=dir.resolve("ShellChrome.dll");
        try {
            check(UiXQualifierTrial.findShellChrome(dir).equals(chrome));
            Files.write(chrome,source);
            check(UiXQualifierTrial.findShellChrome(dir).equals(chrome));
            // Names other than the exact case-folded DLL are not candidates.
            Files.write(dir.resolve("ShellChrome.dll.bak"),source);
            Path alternate=dir.resolve("shellchrome.dll");
            if(!Files.exists(alternate)) {
                Files.write(alternate,source);
                try { refused(()->UiXQualifierTrial.findShellChrome(dir)); }
                finally { Files.deleteIfExists(alternate); }
            }
            check(UiXQualifierTrial.findShellChrome(dir).equals(chrome));
            Files.write(target,source);
            check(UiXQualifierTrial.stage(target,backup,pair,true));
            check(Arrays.equals(Files.readAllBytes(target),multi));
            check(!UiXQualifierTrial.stage(target,backup,pair,false));
            check(Arrays.equals(Files.readAllBytes(target),source));
            check(UiXQualifierTrial.stage(target,backup,spec,true));
            check(Arrays.equals(Files.readAllBytes(target),changed));
            check(Arrays.equals(Files.readAllBytes(backup),source));
            check(!UiXQualifierTrial.stage(target,backup,spec,false));
            check(Arrays.equals(Files.readAllBytes(target),source));
            check(!Files.exists(backup));
            // The current Android platform may deny an unrelated permission
            // metadata operation. A failure during backup preparation must
            // preserve the unmodified guest file.
            refused(()->UiXQualifierTrial.stage(target,backup,spec,true,
                (a,b)->{throw new IOException("metadata unavailable");}));
            check(Arrays.equals(Files.readAllBytes(target),source));
            check(!Files.exists(backup));
            // Interrupted initial preparation: the copy is saved but the
            // original guest file has not yet been replaced.
            Files.write(backup,source);
            UiXQualifierTrial.stage(target,backup,spec,false);
            check(!Files.exists(backup));
            // Known exact trial can always be inverted, even without the copy.
            Files.write(target,changed);
            UiXQualifierTrial.stage(target,backup,spec,false);
            check(Arrays.equals(Files.readAllBytes(target),source));
            // Foreign image: normal start is untouched, experiment refused.
            Files.write(target,unknown);
            UiXQualifierTrial.stage(target,backup,spec,false);
            check(Arrays.equals(Files.readAllBytes(target),unknown));
            refused(()->UiXQualifierTrial.stage(target,backup,spec,true));
            check(!Files.exists(backup));
            // An unrecognized image changed during an active trial is not
            // overwritten; keep the original copy for recovery.
            Files.write(backup,source);
            refused(()->UiXQualifierTrial.stage(target,backup,spec,false));
            check(Arrays.equals(Files.readAllBytes(target),unknown));
            check(Arrays.equals(Files.readAllBytes(backup),source));
            Files.write(target,changed); Files.write(backup,unknown);
            refused(()->UiXQualifierTrial.stage(target,backup,spec,false));
            check(Arrays.equals(Files.readAllBytes(target),changed));
        } finally {
            Files.deleteIfExists(backup); Files.deleteIfExists(target);
            Files.deleteIfExists(chrome); Files.deleteIfExists(dir.resolve("ShellChrome.dll.bak"));
            Files.delete(dir);
        }
        System.out.println("Local qualifier trial: exact transformation, atomic staging, recovery and mismatches pass");
    }
}
