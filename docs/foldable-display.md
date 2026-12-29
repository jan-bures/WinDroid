# Foldable display compatibility

The goal is to reflow the actual Windows shell on both the cover and inner displays, with no distorted content, cropped controls or lost touch input when folding or unfolding.

## Why it is not just a SurfaceView resize

The Android app currently boots the known working 1440×2560 guest mode. The upstream [graphics notes](research/07-graphics.md#11-the-real-mobileui-towards-m6) report missing resolution-specific UIX shell resources at 1080×2400, and later report the same failure at 1080×1920 and 720×1280. The supplied Windows image contains only the 1440×2560 shell resource set. A working `z width height` protocol and `resize_screen` in the kernel are not proof that the Mobile UI compositor can re-create its primary surface or resolve missing resources. Display mode descriptions in `kernel/src/win32k/dxgk.cpp` still use startup dimensions, and scanout rejects mismatched frames.

## First stage: host-side frame and touch lifecycle

The renderer now sizes its surface to the **reported guest frame**, fits that frame without stretching, waits for the correct Android buffer dimensions, and cancels in-progress gestures when geometry changes. Synthetic tests cover narrow and wide viewport mapping and edge clamping. This is infrastructure for actual resolution changes, not a claim that the guest now reflows: the normal boot still selects 1440×2560. Do not select an arbitrary guest resolution by default before verifying the MobileUI resource and mode transitions.

## Next validation gates

1. On a disposable native ARM64 guest, record only the dimensions of the measured Android viewport in closed and open states, with display cutout/insets and orientation accounted for. Use real dimensions, not model-name guesses.
2. Verify compatible original resolution assets from authorized packages or a technically correct resource-selection fallback; do not distribute Microsoft resource files. Keep the existing default render path and provide a safe rollback for an unsuccessful experimental display switch.
3. Test the display mode negotiation, primary swapchain recreation, actual frame dimensions and returned touch mapping on each supported aspect ratio. Do not claim reflow from a scaled picture. A failed switch must restore the known-good mode without erasing guest data or requiring another Windows installation.
4. Exercise Start, all-apps, Calculator and Photos on the cover display, unfold while Calculator is open, verify its current result and UI controls remain usable, then fold back. Repeat while an app is scrolling, and verify rotation if enabled. Confirm navigation buttons are visible and aligned, no cropped touch targets, no stuck pointers, no black/stale frames, and no restart or data loss. Record actual resolution and latency for each transition.
5. Keep the normal package intact until a signed, compatible update can be installed without resetting its drive. A passing host geometry test or CI build is not physical-device acceptance.
