// Standalone kernel test only. Never take ownership of a guest file or move its cursor.
#![no_std]

use sha2::{Digest, Sha256};

#[panic_handler]
fn panic(_: &core::panic::PanicInfo) -> ! {
    unsafe { libc::abort() }
}

// The prebuilt Android compiler_builtins archive references this personality
// even for panic=abort. Never allow an unwind through this no_std C boundary.
#[cfg(target_os = "android")]
#[no_mangle]
pub extern "C" fn rust_eh_personality() -> ! {
    unsafe { libc::abort() }
}

/// # Safety
/// The kernel caller supplies a readable 64-byte lowercase digest.
#[no_mangle]
pub unsafe extern "C" fn resource_matches(fd: i32, bytes: usize, digest: *const u8) -> bool {
    let mut hash = Sha256::new();
    let mut buf = [0u8; 4096];
    let mut offset = 0;
    while offset < bytes {
        let count = buf.len().min(bytes - offset);
        let n = libc::pread(fd, buf.as_mut_ptr().cast(), count, offset as libc::off_t);
        if n <= 0 || n as usize > count {
            return false;
        }
        hash.update(&buf[..n as usize]);
        offset += n as usize;
    }
    let hex = b"0123456789abcdef";
    let expected = core::slice::from_raw_parts(digest, 64);
    hash.finalize()
        .iter()
        .zip(expected.chunks_exact(2))
        .all(|(&b, pair)| {
            pair[0] == hex[(b >> 4) as usize] && pair[1] == hex[(b & 15) as usize]
        })
}
