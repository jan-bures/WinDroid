//! Copies what has changed in the kernel's picture into the window of the app.
//!
//! An Android canvas can do that too, but it goes through every pixel twice and takes the whole picture each time.

/// Blue, green, red, nothing: the kernel's order. The window has red first.
///
/// # Safety
/// Both are `n` pixels of 4 bytes, `from` in memory that somebody else may be writing to.
#[cfg(target_arch = "aarch64")]
pub unsafe fn copy_row(mut from: *const u8, mut to: *mut u8, n: usize) {
    use std::arch::aarch64::*;
    let order = vld1q_u8([2u8, 1, 0, 255, 6, 5, 4, 255, 10, 9, 8, 255, 14, 13, 12, 255].as_ptr());
    let opaque = vreinterpretq_u8_u32(vdupq_n_u32(0xFF000000));
    for _ in 0..n / 16 {
        let p = vld1q_u8_x4(from);
        let q = uint8x16x4_t(
            vorrq_u8(vqtbl1q_u8(p.0, order), opaque),
            vorrq_u8(vqtbl1q_u8(p.1, order), opaque),
            vorrq_u8(vqtbl1q_u8(p.2, order), opaque),
            vorrq_u8(vqtbl1q_u8(p.3, order), opaque),
        );
        vst1q_u8_x4(to, q);
        from = from.add(64);
        to = to.add(64);
    }
    for i in 0..n % 16 {
        let p = (from as *const u32).add(i).read_unaligned();
        (to as *mut u32).add(i).write_unaligned(p >> 16 & 0xFF | p & 0xFF00 | (p & 0xFF) << 16 | 0xFF000000);
    }
}

#[cfg(any(target_os = "android", test))]
fn matches_frame(frame: (i32, i32), surface: (i32, i32), stride: i32, format: i32) -> bool {
    frame == surface && stride >= frame.0 && matches!(format, 1 | 2)
}

#[cfg(target_os = "android")]
mod android {
    use super::copy_row;
    use std::ffi::c_void;

    #[repr(C)]
    struct Buffer {
        width: i32,
        height: i32,
        /// In pixels.
        stride: i32,
        format: i32,
        bits: *mut c_void,
        reserved: [u32; 6],
    }
    #[repr(C)]
    #[derive(Clone, Copy)]
    struct Rect {
        left: i32,
        top: i32,
        right: i32,
        bottom: i32,
    }
    type Env = *mut *const [*const c_void; 233];
    /// Its number in JNI's table of functions, which never changes.
    const GET_DIRECT_BUFFER_ADDRESS: usize = 230;

    #[link(name = "android")]
    extern "C" {
        fn ANativeWindow_fromSurface(env: Env, surface: *mut c_void) -> *mut c_void;
        fn ANativeWindow_release(window: *mut c_void);
        fn ANativeWindow_lock(window: *mut c_void, out: *mut Buffer, dirty: *mut Rect) -> i32;
        fn ANativeWindow_unlockAndPost(window: *mut c_void) -> i32;
    }

    /// `Native.open(Surface): Long`, 0 if it is gone.
    #[no_mangle]
    unsafe extern "system" fn Java_run_w10m_app_Native_open(env: Env, _: *mut c_void, surface: *mut c_void) -> i64 {
        ANativeWindow_fromSurface(env, surface) as i64
    }

    #[no_mangle]
    unsafe extern "system" fn Java_run_w10m_app_Native_close(_: Env, _: *mut c_void, window: i64) {
        ANativeWindow_release(window as *mut c_void);
    }

    /// `Native.draw(window, ByteBuffer, stride in bytes, width, height, left, top, right, bottom): Int`: how long the
    /// copying took in microseconds, or less than 0 when there is no buffer for it. The caller has looked that the memory
    /// is as large as it says.
    #[no_mangle]
    #[allow(clippy::too_many_arguments)]
    unsafe extern "system" fn Java_run_w10m_app_Native_draw(env: Env, _: *mut c_void, window: i64, picture: *mut c_void, stride: i32, width: i32, height: i32, left: i32, top: i32, right: i32, bottom: i32) -> i32 {
        let address: extern "system" fn(Env, *mut c_void) -> *const u8 = std::mem::transmute((**env)[GET_DIRECT_BUFFER_ADDRESS]);
        let from = address(env, picture);
        let window = window as *mut c_void;
        let mut b: Buffer = std::mem::zeroed();
        // It comes back larger when the buffer does not have the picture before this one.
        let mut r = Rect { left, top, right, bottom };
        if from.is_null() || ANativeWindow_lock(window, &mut b, &mut r) != 0 {
            return -1;
        }
        let began = std::time::Instant::now();
        // RGBA and RGBX
        let valid = super::matches_frame((width, height), (b.width, b.height), b.stride, b.format)
            && !b.bits.is_null() && r.left.max(0) < r.right.min(width) && r.top.max(0) < r.bottom.min(height);
        if valid {
            let (left, top) = (r.left.max(0), r.top.max(0));
            let (right, bottom) = (r.right.min(width).min(b.width), r.bottom.min(height).min(b.height));
            for y in top..bottom {
                let from = from.add(y as usize * stride as usize + left as usize * 4);
                let to = (b.bits as *mut u8).add((y as usize * b.stride as usize + left as usize) * 4);
                copy_row(from, to, (right - left).max(0) as usize);
            }
        }
        let took = began.elapsed().as_micros() as i32;
        if ANativeWindow_unlockAndPost(window) != 0 || !valid { -1 } else { took }
    }
}

#[cfg(test)]
mod tests {
    #[test]
    fn reject_stale_surface_after_panel_switch() {
        let cover = (1080, 2520);
        let inner = (1968, 2184);
        assert!(super::matches_frame(cover, cover, 1088, 1));
        assert!(!super::matches_frame(inner, cover, 2048, 1));
        assert!(!super::matches_frame(cover, inner, 2048, 2));
        assert!(super::matches_frame(inner, inner, 2048, 2));
        assert!(!super::matches_frame(inner, inner, 1080, 1));
        assert!(!super::matches_frame(inner, inner, 2048, 4));
    }

    #[test]
    #[cfg(target_arch = "aarch64")]
    fn red_and_blue_change_places() {
        for n in [0, 1, 15, 16, 17, 100] {
            let from: Vec<u8> = (0..n * 4).map(|i| i as u8).collect();
            let mut to = vec![0u8; n * 4 + 4];
            unsafe { super::copy_row(from.as_ptr(), to.as_mut_ptr(), n) };
            for i in 0..n {
                let p = &from[i * 4..];
                assert_eq!(to[i * 4..][..4], [p[2], p[1], p[0], 255], "{i} of {n}");
            }
            assert_eq!(to[n * 4..], [0; 4]);
        }
    }
}
