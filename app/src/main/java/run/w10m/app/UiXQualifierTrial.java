package run.w10m.app;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.nio.file.Files;
import java.nio.file.LinkOption;
import java.nio.file.Path;
import java.nio.file.StandardCopyOption;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;
import java.util.Arrays;

/**
 * Opt-in, one-boot local image experiment. On the exact known 15254 ARM64
 * UIXMobile image, keep the resource selector's unknown-resolution fallback
 * on the installed 1440x2560 family. The actual packed dimensions, scale,
 * and all other original code remain unchanged.
 * No Windows binaries or resource bytes are included in this project.
 * The ordinary guest loader continues to verify/load the file normally.
 */
final class UiXQualifierTrial {
    private static final Spec UIX_15254 = new Spec(
        1654784, 0x3f598,
        0x91068101, 0x91052101,
        "7ade01c2e6f15fbb28b0a069ef5a755d6e9654d7ddbeb628347cc4c565793992",
        "930d41c6854d426d39d5f31e3054a4303e8439b6290bdbb8f7355e360d1610ae");
    static final class Spec {
        final int length, offset, before, after;
        final String originalHash, patchedHash;
        Spec(int length, int offset, int before, int after, String originalHash, String patchedHash) {
            if (length < 4 || offset < 0 || offset > length - 4 || before == after)
                throw new IllegalArgumentException("Invalid display trial specification");
            this.length=length; this.offset=offset; this.before=before; this.after=after;
            this.originalHash=originalHash; this.patchedHash=patchedHash;
        }
    }

    private static Path image(File drive) throws IOException {
        Path base=drive.toPath().toRealPath();
        Path system=base.resolve("Windows").resolve("System32");
        if (!Files.isDirectory(system, LinkOption.NOFOLLOW_LINKS) ||
            !system.toRealPath().equals(system)) throw new IOException("Unexpected UIX system directory");
        Path target=system.resolve("uixmobile.dll");
        if (Files.exists(target, LinkOption.NOFOLLOW_LINKS) &&
            (!Files.isRegularFile(target, LinkOption.NOFOLLOW_LINKS) || !target.toRealPath().equals(target)))
            throw new IOException("Unexpected UIX image path");
        return target;
    }

    interface PermissionCopy {
        void copy(Path source, Path destination) throws IOException;
    }
    static boolean prepare(File drive, File privateFiles, boolean nativeTrial, PermissionCopy permissions) throws IOException {
        Path backup=privateFiles.toPath().resolve("uix-qualifier-trial.original");
        // An ordinary start may use another Windows image. Never touch that
        // image unless a saved trial requires recovery to be resolved.
        Path base=drive.toPath();
        if (!Files.isDirectory(base.resolve("Windows").resolve("System32")) &&
            !Files.exists(backup, LinkOption.NOFOLLOW_LINKS) && !nativeTrial) return false;
        try {
            return stage(image(drive), backup, UIX_15254, nativeTrial, permissions);
        } catch (SecurityException denied) {
            throw new IOException("Android declined local UIX trial file operation", denied);
        }
    }

    static String digest(byte[] bytes) {
        try {
            byte[] d=MessageDigest.getInstance("SHA-256").digest(bytes);
            StringBuilder s=new StringBuilder(64);
            for (byte b : d) { int n=b&255; s.append(Character.forDigit(n>>>4,16)).append(Character.forDigit(n&15,16)); }
            return s.toString();
        } catch(NoSuchAlgorithmException impossible) { throw new AssertionError(impossible); }
    }

    private static int word(byte[] b,int at) {
        return (b[at]&255) | ((b[at+1]&255)<<8) | ((b[at+2]&255)<<16) | ((b[at+3]&255)<<24);
    }
    private static void put(byte[] b,int at,int v) {
        for(int i=0;i<4;i++) b[at+i]=(byte)(v >>> (8*i));
    }

    static byte[] transform(byte[] input, Spec spec, boolean apply) throws IOException {
        String source=apply?spec.originalHash:spec.patchedHash;
        String target=apply?spec.patchedHash:spec.originalHash;
        int from=apply?spec.before:spec.after, to=apply?spec.after:spec.before;
        if(input.length!=spec.length || !digest(input).equals(source) || word(input,spec.offset)!=from)
            throw new IOException("Unrecognized UIX image; display trial not applied");
        byte[] output=Arrays.copyOf(input,input.length);
        put(output,spec.offset,to);
        if(!digest(output).equals(target)) throw new IOException("UIX display trial digest mismatch");
        return output;
    }

    private static byte[] read(Path path, Spec spec) throws IOException {
        if(!Files.isRegularFile(path,LinkOption.NOFOLLOW_LINKS) || Files.size(path)!=spec.length)
            throw new IOException("Unexpected UIX trial file");
        byte[] bytes=Files.readAllBytes(path);
        if(bytes.length!=spec.length) throw new IOException("UIX trial file changed during read");
        return bytes;
    }

    private static void replace(Path to, byte[] bytes, Path permissionSource, PermissionCopy permissions) throws IOException {
        Path parent=to.getParent();
        Path part=Files.createTempFile(parent,".uix-trial-",".part");
        try {
            try(FileOutputStream out=new FileOutputStream(part.toFile())) {
                out.write(bytes); out.getFD().sync();
            }
            permissions.copy(permissionSource,part);
            // No non-atomic fallback: original or complete verified trial.
            Files.move(part,to,StandardCopyOption.ATOMIC_MOVE,StandardCopyOption.REPLACE_EXISTING);
        } finally { Files.deleteIfExists(part); }
    }

    /** Restore any interrupted trial first; do not overwrite unrecognized files. */
    static boolean stage(Path target,Path backup,Spec spec,boolean apply) throws IOException {
        return stage(target,backup,spec,apply,(source,destination) -> {
            try { Files.setPosixFilePermissions(destination,Files.getPosixFilePermissions(source,LinkOption.NOFOLLOW_LINKS)); }
            catch (UnsupportedOperationException nonPosixHost) { /* Synthetic fixture on a non-POSIX host. */ }
        });
    }
    static boolean stage(Path target,Path backup,Spec spec,boolean apply,PermissionCopy permissions) throws IOException {
        boolean saved=Files.exists(backup,LinkOption.NOFOLLOW_LINKS);
        if(!Files.exists(target,LinkOption.NOFOLLOW_LINKS)) {
            if(saved||apply) throw new IOException("UIX trial image is missing");
            return false;
        }
        // Stock boots using unrelated images should remain untouched.
        if(!Files.isRegularFile(target,LinkOption.NOFOLLOW_LINKS) || Files.size(target)!=spec.length) {
            if(saved||apply) throw new IOException("Unexpected UIX trial image");
            return false;
        }
        byte[] current=read(target,spec);
        String currentHash=digest(current);
        if(saved) {
            byte[] original=read(backup,spec);
            if(!digest(original).equals(spec.originalHash)) throw new IOException("Invalid UIX recovery copy");
            if(currentHash.equals(spec.patchedHash)) {
                if(!Arrays.equals(transform(current,spec,false),original))
                    throw new IOException("UIX recovery copy mismatch");
                replace(target,original,target,permissions);
                current=read(target,spec);
                currentHash=digest(current);
            }
            if(!currentHash.equals(spec.originalHash))
                throw new IOException("Unknown UIX image after trial; original retained for recovery");
            Files.delete(backup);
        } else if(currentHash.equals(spec.patchedHash)) {
            // Recover an exact interrupted trial even if its private copy
            // was removed; the inverse is checked against the original digest.
            replace(target,transform(current,spec,false),target,permissions);
            current=read(target,spec);
            currentHash=digest(current);
            if(!currentHash.equals(spec.originalHash)) throw new IOException("UIX recovery failed");
        }
        if(!apply) return false;
        byte[] trial=transform(current,spec,true);
        // Durable original first, before replacing the guest's own file.
        replace(backup,current,target,permissions);
        if(!digest(read(backup,spec)).equals(spec.originalHash)) throw new IOException("UIX backup verification failed");
        replace(target,trial,target,permissions);
        if(!digest(read(target,spec)).equals(spec.patchedHash)) throw new IOException("UIX trial verification failed");
        return true;
    }
}
