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

## Follow-up source audit

At the existing host geometry milestone, a real resize needs more than sending
a new viewport:

- `Session.kt` creates `Link` with the fixed WIDTH and HEIGHT. The
  `seen(yes)` lifecycle sends those values again (or 0,0 to hide); it is not
  a viewport measurement. Keep that default until an experimental mode is proven.
- `Link.kt` serializes `z w h` on its output executor. The live client branch
  in `kernel/src/win32k/host.cpp` stores its dimensions, marks visibility and
  wakes the display loop. `arrange` later calculates screen dimensions, calls
  `resize_screen`, and publishes a new frame descriptor when the dimensions
  change. This path is distinct from the test-only immediate `take_line` path.
  An acknowledged host framebuffer is not evidence that Windows itself reflowed.
- In `kernel/src/win32k/dxgk.cpp`, the signal geometry, QueryDisplayConfig source
  mode, preferred mode and Mobile DXGI/private display information (-2/-11)
  read `g_config.screen_w/h`. A host resize must eventually make these
  consistent with the accepted guest mode, under the same synchronization as
  the screen update. Check display-mode enumeration, monitor geometry and
  scanout dimensions against the same snapshot. Do not merely replace all
  startup dimensions blindly; establish which reports describe the active
  mode and which describe the preferred panel.
- Compare resource resolution, mode reports, primary allocation/flip geometry,
  the full new frame and touch mapping in sequence. Log dimensions and elapsed
  time only, not Windows user content. Start with a synthetic/desktop renderer
  mode-switch probe to separate kernel geometry from Mobile shell incompatibility.
  Then (only on a separately authorized disposable Mobile guest) try a documented
  resource-compatible mode, with the original 1440×2560 path preserved, and
  compare the same app open before and after the change. Never treat the old
  fixed-shell stretched or letterboxed as native reflow.

No resize behavior was changed by this audit. Actual Mobile shell resource
availability, display-change notifications, compositor reallocation and
round-trip physical reflow still require separate evidence.

### Narrow mode-reporting foundation

The virtual panel now reports source, target, preferred and DXGI mode-list dimensions from a live screen snapshot taken under the same user lock used by `arrange` and `resize_screen`. The one advertised mode remains 60 Hz; the default startup size is still 1440×2560. A native-host C++ compile-time matrix checks the serialized fields for synthetic cover, inner, default and rotated sizes. This does not execute the Windows calls, prove compositor reallocation, or resolve missing UIX resources. The next guest test should assert all mode-reporting APIs agree with the first fresh full frame after a mode switch, before attempting the Mobile shell round trip.

### Scanout transition acceptance

Once the compositor has flipped, a size change starts a new generation. The host
keeps the previous descriptor and suppresses dirty notifications during the
transition. The allocation (including shared texture reopens) and submission
before the GPU wait must belong to this generation. Only an implicit whole
frame or one explicit full rectangle can establish the first new frame. A
bounding box around sparse damage is insufficient. Later damage can be partial.
The desktop software composer before the first flip retains its existing path.

The host checks a three-second timeout at each arrange. Timeout restores the
last confirmed metrics and keeps the old pixels. It suppresses repeats of
that same failed target until a different size is requested. A fresh submission
can resume the last confirmed primary on rollback without advancing the marker.
This cannot repair a crashed shell. Keep the fixed phone profile until an
authorized guest demonstrates resource loading and swapchain recreation.

Run the Tests workflow for both Linux architectures. The delayed-producer
control exercises the shared decision code with synthetic pixels. On a disposable
guest, correlate each full-present log generation and marker with a matching
descriptor, original Start and Calculator layout changes, preserved result and
aligned edge taps across cover, inner and cover. Neither a host frame count
nor a marker alone proves application reflow. Enable POCKETNT_FLIPSTATS=1 in
a diagnostic session for mean UserGuard wait and hold times over successful
flips. Compare the same scrolling workload with and without mode transitions.

### Input and density during transitions

The Android client opts in with the suffix `g` on its initial `z w h` line.
The desktop frame descriptor then carries a fifth number, the generation.
Each `T` packet ends with `g generation` from the gesture's original frame.
Clients that do not opt in retain the old descriptor. During a resize the kernel
cancels contacts and rejects pending or obsolete tagged input, including queued
raw contacts. The Android renderer waits for a successful draw into a buffer
of matching dimensions before accepting a new gesture.

Panel measurements and DPI now follow one live dimension pair. The original
virtual 5.2-inch diagonal is preserved. This gives synthetic scale values of
400%, 300%, 400%, 300% for startup, cover, inner and cover. These are computed
guest metrics, not measured hardware DPI or proof of available resource packs.

A remaining compositor blocker is that `DwmAsyncNotifyDisplayModeChange` in
`kernel/src/dcomp/answers.inc` is a generated constant answer. The current
`NtGdiDdDDISetDisplayMode` validates only the device. Posting WM_DISPLAYCHANGE
to desktop windows cannot establish that the Mobile compositor recreated its
primary. Trace mode queries and the first new allocation on an authorized test
guest before enabling any automatic request. A generation tag is for rejecting
stale input and does not establish exclusive ownership of shared framebuffer
memory during a concurrent Android read.
