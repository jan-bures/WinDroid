package run.w10m.app;

import java.nio.file.Files;
import java.nio.file.Path;

public class DeploymentEvidenceTest {
    public static void main(String[] args) throws Exception {
        String text = DeploymentEvidence.sample("other HRESULT=0x80000001\nDockingControllerHost HRESULT=0x80073CF3 private\n42EB8343-F0BF-4208-BCC6-52F5E308E81B error code: 0x800B010A\nDockingControllerHost address=0xdeadbeef\nDockingControllerHost hr=0x80073CF3\n");
        if (!text.equals("4 package-name lines; labeled codes 0x80073cf3, 0x800b010a")) throw new AssertionError(text);
        Path root=Files.createTempDirectory("deployment-evidence-test-");
        Path logs=Files.createDirectories(root.resolve("windows/system32/winevt/logs"));
        Path current=root.resolve("current.log"), previous=root.resolve("previous.log");
        Files.writeString(logs.resolve("Microsoft-Windows-AppXDeploymentServer%4Operational.evtx"),"abc");
        Files.writeString(current,"DockingControllerHost HRESULT=0x80073CF3 secret\n");
        String report=DeploymentEvidence.inspect(root.toFile(),current.toFile(),previous.toFile());
        if (!report.contains("AppX deployment events: present, 3 bytes (not parsed)") || !report.contains("AppX packaging events: not found") || !report.contains("1 package-name lines; labeled codes 0x80073cf3") || !report.contains("Previous kernel log: unavailable") || report.contains("secret")) throw new AssertionError(report);
        System.out.println("Deployment evidence fixed-channel and package-code tests passed");
    }
}