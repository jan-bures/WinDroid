# Foldable display compatibility

The goal is to reflow the actual Windows shell on both the cover and inner displays, with no distorted content, cropped controls or lost touch input when folding or unfolding.

## One Lab installation from version 19

Use only the protected, manually signed **WinDroid Lab** artifact for
`io.github.janbures.windroid`. The disposable probes described below are
historical. Their data stays in their own sandboxes. PR artifacts do not
carry the persistent certificate. Never uninstall Lab to resolve a mismatch.

1. Shut down Windows normally. Check the actual installed APK against the
   candidate using [the preflight](building.md#signing) with
   `--expected-cert 35820d4c0e6c8c0a74a67def3a92b8923545d3c99878a2dcb41f6199c0bd17ce`.
   Verify the reviewed commit, artifact digest and increasing code separately.
   Use Android's normal update. Do not clear storage.
2. Check the same installed image and a previously recorded guest file or
   setting. A completed Lab drive in `files/windows` does not need another
   pack. If an existing guest unexpectedly asks for installation or repair,
   stop and inspect the state before taking action. If Lab never had a guest,
   only then use the normal authorized image and personal setup flow.
3. Both switches start off. **Record display samples** alone observes the
   default session. **Answer display scale range queries** also enables
   sampling. Enable it before starting Windows for the trial. Neither switch
   arms a change. Use Logs → Kernel or Previous → **Preview display report**
   for filtered numbers. The ordinary Copy icon still copies raw logs and
   can include personal data.
4. Follow the [one-reboot trial](#one-reboot-scale-trial) steps below in Lab,
   ignoring the old installation instructions and using the preview button
   instead of Copy. Verify 400 → 350 → 400 before turning both switches off.
   Disabling range queries cancels an outstanding arm. If abandoning an
   active trial, save the report and shut down normally. The next start
   defaults to 400%. Never reset the drive for a failed diagnostic.

### One live viewport trial in Lab

This opt-in experiment uses the existing Lab drive. It can crash the
compositor. Save work first. No mode preference, resource file or registry
override is installed. Every new session begins at 1440×2560. The usual
in-place APK update and guest setup checks above still apply.

1. Before starting Windows enable **Record display samples** and leave
   **Answer display scale range queries** off. Finish normal setup first.
   The trial button is available only for a sampled boot after setup.
2. **Negative control.** Record a checkpoint, unfold with Calculator showing
   42 and observe the unchanged result. Record a second checkpoint. Compare
   the parent, child, proposed and drawn sizes in the current Kernel
   preview. Require a stock full frame, rising copy counts, the same manager
   and generation, and no live request. Parent resizing alone cannot pass.
3. On the open Fold keep Calculator visible behind Lab settings. Confirm
   **Try Fold resize once**. The foreground activity has ten seconds
   to sample the current parent after visible system bars and cutout.
   Supported widths are 1968 and 1080 with heights 1984–2184 and 2320–2520
   respectively. Other geometry is refused. Hold posture fixed. The first
   test requests one guest mode and a stock return. It does not automate
   a cover → inner → cover sequence.
4. Capture Calculator, its result, both edge taps and Start while the
   target is active. **Request original size** ends the trial early.
   Otherwise the host requests stock after 30 seconds. A missing full
   target submission after three seconds restores the old geometry.
   A failed return keeps input gated. If Windows
   freezes, use Lab's Android menu to turn Windows off, then start it again.
   On process exit use the normal start or retry action. Save Kernel or
   Previous before another restart. Never clear storage or reinstall.
5. The filtered `live` row contains phase, panel width, height, generation
   and last observed manager PID. Phases are 0 refused, 1 requested,
   2 returning, 3 stock committed, 4 return failed, 5 retained stock buffer
   presented again (Lab22 onward). Always verify subsequent input and
   additional guest copies. Earlier phase 5 only restored metrics. No second trial can start
   on that connection after submission.
6. Require actual `rebind` and `commit` for the target and return with
   distinct generations and markers, the original presenter, fresh full
   copies and visible guest layout changes with retained state. Inspect
   `invalidate`, `received`, `asset`, `uixasset` and `resource` separately.
   Missing events, cached assets, host drawing or a new Windows process
   alone cannot establish success. No physical pass is recorded yet.

### Physical evidence on the Fold

The following observations were reported from the authorized native ARM64
Fold test, independent of the cloud host tests. No screenshots or guest
files are in the repository.

* **Update and retention passed.** The installed version 18 APK matched
  the archived persistent artifact (SHA-256 starting `beb1a5fa90b7`).
  Android updated Lab in place to [version 19](https://github.com/jan-bures/WinDroid/actions/runs/52791227737/artifacts/18258001969)
  from `686c88b`. The installed bytes matched SHA-256
  `1ad8be5e8e1af0e26dfc978b97e405b33840bec9d99f80eb0a0e24e6b2717cc1`.
  Windows reached Start directly without a download, repair or setup.
  Both switches were off. Image download and package review remained
  visible. Only Lab remained after the obsolete probes were retired.
* **Original Windows density change and rollback passed** in the earlier
  Scale Trial build `12e0881` on the 1080×2520 cover. After `arm 1 1`,
  the original Display page accepted one detent left. Apply and Restart
  now produced the broker result `request -4 24 -1 0 0`. The following
  measurements use identical screenshot canvas sizes. No effective DPI
  query was captured. The Calculator result 6 × 7 = 42 was entered and
  checked after the restart.

| Guest session | Compositor PID | Panel scale | Photos+ icon width | Quick actions per row |
| --- | ---: | ---: | ---: | ---: |
| Initial | 24549 | 400% | 120 px | 4 |
| Windows restart | 9349 | 350% | 105 px | 5 |
| Normal shutdown and start | 14075 | 400% | 120 px | 4 |

Each session recorded a full 1440×2560 submission at generation 1.
The range offset changed from 0 to −1 and back to 0. The icon ratio
105/120 = 350/400 and the changed column count corroborate the shell
layout change. The Android process survived, but the compositor restarted.
### Lab20 physical result and the next controlled change

The authorized Fold test updated Lab19 in place to [Lab20](https://github.com/jan-bures/WinDroid/actions/runs/52809002741/artifacts/18265631284)
at `40a4faa`. The installed APK matched SHA-256
`d11968e484b8cb72589bf018807b4b90af996f3c5164b4331a2f6b096da96fb0`.
Windows reached Start without setup or a download. Sampling was enabled,
scale range disabled. Android PID 15959, host 18238 and presenter 18500
survived the trial.

* The 1080×2520 cover proposed 1080×2384 and 1080×2418 after insets.
  The inner parent proposed its whole 1968×2184 content while the child
  was 1229×2184 and the drawn frame 1440×2560 generation 1. Stock marks
  1 and 2 counted 400/7 and 406/17 full/partial copies. Calculator showed
  42 on the cover and 7 after unfolding. Intervening input is possible.
  Retention across that unfold is inconclusive. The tester entered 42
  again on the inner screen before arming.
* At 2231624615 ms mark 3 showed 1440×2560 at 400%, generation 1,
  406/18 copies. At 2231624630 the host requested 1968×2184 generation 2
  and published the invalidation. The manager read stamp 1 at 4631,
  queried the new configuration three times at 4666 and received a
  mode-change status on presenting generation 1 at 4719. Times hereafter
  use the final four digits of the same monotonic clock.
* Four recorded manager allocations at 4738, 4747, 4756 and 4784 all
  requested 1440×2560, pitch 5760, 14745600 bytes, **generation 2**.
  No target rebind or commit appeared. Neither did a new asset, uixasset
  or resource row. The old per-site caps cannot rule out other allocations
  or lookups. Those four extents came from the guest allocation descriptors
  before primary validation. Changing only the ticket cannot make them fit.
* At 7632 (3002 ms) the host requested stock generation 3. The same
  manager read stamp 2 at 7633, queried stock twice, bound at 7658 and
  7665 and committed `1440 2560 3 2 3` at 7673. Phase 3 followed.
  Screenshots at 1, 4, 10 and 35 seconds showed the fitted Calculator
  with 42. After recovery 42 + 1 gave 43 and Start worked. At 2231697392
  mark 4 recorded 4410 full and 1 partial copy at generation 3. This
  confirms a real stock return without reboot. The target never committed.

**Lab21 hypothesis.** Build 15254 DisplayManager enumerates monitors,
reads the monitor rectangle and DPI, checks current and native orientation
and separately queries the active path. UIXn has an update path that
passes a monitor handle through UIXRender's SpUpdateMonitorHandle to
dwmmobile's UpdateMonitorHandle for an existing render target. The
observed WNF read does not prove this path ran. Lab20 kept the same
HMONITOR on a changed rectangle. A cached target keyed by monitor identity
is a testable explanation, not an established cause.

**Lab21 physical failure, 5623ce1.** After the v20 → v21 update, the
installed guest started normally. On the inner panel Calculator showed
42. Android PID 28068, host 28446 and presenter 28927 remained recorded.
At mark 2, presenter generation 1 had 721 full and 5 partial copies.
The trial retired the previous HMONITOR and issued a new one. At
2232914431 the requested size was 1968×2184, generation 2. The presenter
received the invalidation, enumerated that rectangle and read three
matching source/target paths. At 4458 and 4459 (same timestamp prefix)
it reported `requery 1 2` then `bindmiss 1440 2560 87 1 2`. This
identifies the old generation, without establishing object identity.
`choices 2 0 0 1` excludes other sizes and shared opens. No resource
lookup was visible in the filtered samples.

At 2232917434 stock was reattached with generation 3. The invalidation
was received and phase 5 followed at 2232917691. Mark 3 at 2232978927
still showed presenter 28927 generation 1 and 721/5. Screenshots at
1/4/10/35 seconds and attempted addition showed 42 throughout. Only
Lab's Turn off → Windows is off → Start restored original Start, without
repair, setup or download. Android survived, Windows restarted.

**Lab22 recovery experiment.** Keep the Lab20 monitor handle. The
[primary selection contract](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/d3dkmthk/nf-d3dkmthk-d3dkmtsetdisplaymode)
requires a primary matching GDI dimensions. A mode-changed Present status
invites a requery but carries no buffer geometry. If the original manager
selects a valid, previously confirmed stock generation before the target
commits, cancel the trial under the display lock, restore stock metrics
first and only then bind at stock. Invalid device, size, pitch, format or
generation cannot trigger that path. No buffer is relabeled. A retreat
can shorten the trial and is itself a failed target.

On either uncommitted return, require a new full manager submission on
the return ticket before publishing a descriptor or accepting input.
The selected stock device can rotate buffers of its generation. The
target still requires its selected primary. A stalled return now fails
after three seconds. Check `resumed 1440 2560 1 3` for a retained
generation or `resumed 1440 2560 3 3` plus stock commit for a new
generation. Then verify 42 + 1, Start and a rising copy count. Save the
report before a guest restart. No target-sized primary is forced.

| Event | Values |
| --- | --- |
| path | query flags, source width/height, target active width/height |
| output | display-info type, structure size, width, height, generation |
| enumerate | returned monitor width, height, generation |
| devmode | mode index, width, height, generation |
| source | flip width, height, selected object and serial match, allocation generation, submission ticket |
| candidate | same selected object, shared, device matches, allocation generation, request ticket |
| opened / release | shared open or handle release width, height, format, allocation generation, observed ticket |
| retreat / resumed | width, height, allocation generation, return ticket |
| other | other allocation width, height, format, flags, generation |
| choice | allocation width, height, format, creation flags, generation |
| bindmiss | rejected primary width, height, format, allocation and requested generations |
| choices | target generation, target-sized allocations, stock-sized allocations, rejected primary candidates |

The summary counts successful allocation objects of the original presenter
during the target phase, independent of the detail cap. It excludes other
sizes. A matching size could be an offscreen texture. A bindmiss counts a
candidate reaching primary validation, excluding earlier device, caller
or timeout errors. The bounded release samples describe handle drops only. If only stock sizes recur after correct
output reads, investigate the swap-chain recreation caller. If target
buffers reach bindmiss, check ownership, format, pitch and generation.
Only a target commit with changed guest layout can pass.

### Lab22 physical result and Lab23 guest experiment

Lab22 on the unfolded Fold retained the installed drive. At 2239389012
presenter 23818 was asked for 1968×2184. Enumeration and active paths
matched. The 1440×2560 source and `candidate 1 0 1 1 2` identify the same
selected, nonshared, same-device generation 1 primary. At 2239389030
Lab retreated and rebound it at stock, then reported resumed and phase 5.
The 18 ms interval ended with our cancellation. This does not establish
that Windows refused a different mode. Copies rose from 1269 to 1731
before and to 2341 after. The fitted image stayed at x369–1598, 42 + 1
gave 43 and Start returned under Android PID 23352. Recovery passed.

Lab23 updates the project's own Windows ARM64 Calculator+ to 1.0.13 using
the existing preboot overlay. The pack and Microsoft files stay unchanged.
The package identity, resources and app data paths stay the same. This
version was built with Debian LLVM/LLD 19.1.7 and apps/build.py against
the authorized image's metadata and imports. On an isolated copy of the
eight package files, replacing the manifest and executable, restoring
the originals and reapplying the replacements matched all hashes.
This file test does not exercise Windows registration or boot.

1. After an in-place Lab update and normal boot, keep samples on and
   scale queries off. Open Calculator+ in Standard mode. Verify the new
   menu entry, enter 42, record a checkpoint and capture its DIP readout.
   If the entry is absent, stop and check overlay sync and registration.
2. Select **Try adaptive layout** inside Calculator+. Within 90 seconds
   run **Try Fold resize once** in Lab as above. The app samples its
   own DisplayInformation at 100 ms intervals while armed. After seeing
   stock it can call [TryResizeView](https://learn.microsoft.com/uwp/api/windows.ui.viewmanagement.applicationview.tryresizeview)
   once for the measured Fold display and once on stock return, using
   raw pixels divided by the guest's scale. It never sets system scale.
3. Capture the menu during and after. The first pair is the measured
   XAML root in effective pixels, the parenthesized pair the last different
   size observed while armed. Waiting means no qualifying target request,
   N/A indicates an unavailable call, and Accepted or Declined describes
   the target API result only. Separately check the guest's actual layout.
   A 480 DIP or wider near-square root with enough height can place
   history beside standard keys. A narrow cover should have one column.
   **Stop adaptive layout** or expiry restores normal layout policy.
   Use Lab's stock return to end the separate panel trial.
4. Win32k now fits visible unowned full-panel CoreWindows on the owning
   queue, keeping normal window-position callbacks. A `viewport` row
   reports old and resulting client dimensions plus generation. This
   is independent of the XAML measurement. Valid flips of the retained
   stock chain can continue for up to 750 ms before a mode requery to
   allow those callbacks to run. This interval is experimental. A
   `retained` row carries source dimensions, allocation and submission
   generations. It cannot confirm the target or enable its input.
   A real stock reselection can still end the experiment earlier.
5. Require a full new target commit, visible reflow, edge input, retained
   state, stock return and fresh copies. Check Start separately. An app
   size event alone is partial progress. Test each posture separately
   with a new session between manual trials. Automatic folding remains off.

### Lab23 physical result and Lab24 native boot

On the open Fold, Calculator+ 1.0.13 reported 360×568 DIP and later
Declined. The request at 2241318909 reported 1968×2184 in the monitor
and source/target paths. At 2241318934 the retained source was still
1440×2560. Return began at 2241321940 and stock output resumed by
2241321958. Presenter 10962 advanced from 1306 to 1978 full copies.
Calculator+ retained 42, added 1 and Start worked. No target commit
or viewport row was captured. The menu does not timestamp the API call.
Mobile MinUser keeps windows and queues in the client process
(kernel/src/win32k/minuser.cpp). The desktop Fit queue cannot be assumed
to reach these windows. Preserving the stock chain alone was insufficient.

**Lab24 on the unfolded Fold.** At 2242726903 the profile applied
1968×2184 to the session registry (shellmode result 3). Windows asked to
restart within seconds. No target bound or full row was captured. Even
after manual stock start, the screen still showed Goodbye at 90 seconds.
Presenter 26706 reported 1133 full and 6 partial stock copies by 2243032425.
That establishes neither visible recovery nor the cause of the exit.

**Lab25 separates the installed resource family from the panel.** Lab24
overrode the existing 1440×2560 Width and Height in the machine
LogicalResolution key. On build 15254 ShellChromeAPI queries this key
before its GDI fallback, and the image lacks Fold-named libraries.
Leave both values alone at mount. Only the panel, connection and reconnect
path request the measured portrait mode. Windows can write its own values.
Width, Height and Resolution writes on that exact key during the trial
remain session-only. Other guest changes persist normally. No key or
library is installed. UIXMobile may still choose a different qualifier.
An unchanged selector could also constrain layout. Check both on device.

**Lab25 physical result and Lab26 hypothesis.** Two normal boots and the
explicit recovery after the alternate attempt displayed responsive Start.
The alternate attempt recorded `shellmode 1968 2184 4` and termination
cause 5 with status 0xE0554958 roughly 1.6 seconds later, with no bound or
full event. The previous kernel log confirmed that status. The historical
UIX resource errors use the same code, but the exact missing resource in
the Fold attempt is not proven. Retaining the LogicalResolution registry
pair alone was insufficient.

The next experiment separates the *initial* UIXMobile qualifier query
from the physical display. For the one-shot boot only, before a first
confirmed present, DWM's direct UIXMobile HORZRES/VERTRES calls through
known GDI wrappers return the installed 1440×2560 resource-family pair.
All other callers and all other metrics retain the real target dimensions;
this expires on a confirmed present or generation change. The numerical
`uixcaps` rows report cap index, returned value, actual width and height.
This deliberately leaves the existing guest files unchanged. If UIX
caches these dimensions for layout, the result can still be wrong: require
native target bind/present, actual Start layout and app bounds, and edge
input, not just a successful startup. Missing `uixcaps` indicates the
restricted compatibility branch did not run. No claim of support for
arbitrary aspect ratios until measured. If the branch is not reached or
fails to enable true layout, trace the actual resource qualifier path
and use its narrower interface rather than extending a global metrics lie.

**Lab27/28 Mac ARM64 Android16 VM, measured; Lab29 hypothesis.** The
configured guest cold-boots and recovers at stock size. The native inner
boot at 1968×2184 got past compositor initialization: DWM requested the
1440×2560 qualifier in both direct GDI calls, opened both installed data
asset families successfully, bound a 1968×2184 allocation with stride
7872, and produced three full present samples. Android reported the same
1968×2184 frame and no viewport fit, but the display stayed black and
Start never appeared. The subsequent ordinary stock boot was responsive.

The Lab28 report reads early and late complete numeric rows even when
fatal traces overwhelm the ordinary log tail. It captured a *different*
process requesting attributes of UIXMobileAssets480x800.dll in System32,
with OBJECT_NAME_NOT_FOUND (0xC0000034); the repeating hard error
0xF0554958 and termination 0xE0554958 were observed in the guest log.
The earlier display role check named start.exe, not the actual
Programs/Start/starthost.exe (see [shell notes](research/03-shell.md#4-how-start-is-drawn)).
The unidentified process may be StartHost; this is a hypothesis, not a
verified process identification. StartHost is a distinct UIX client and
its initial qualifier query can happen after DWM's first present.

Lab29 identifies that shell host and permits the same direct UIX query
only during its own initial resource selection in the one-shot generation,
ending when that process successfully opens the existing UIX data asset.
The DWM gate, ordinary app metrics, real panel geometry, and file access
rules stay unchanged. A hard-error sample records the numeric status in
the caller's role; it does not change error handling. The report preserves
first bootstrap samples as well as late events during a restart loop.
Require target Start and app navigation without a host fit; if StartHost
is not the failing role, identify the actual role rather than allowing all
processes to use the bootstrap qualifier.

**Lab29 Mac VM result, measured.** The hypothesis is confirmed: both
1968×2184 and 1080×2520 cold guest boots reached the genuine Start
screen, with no host fit or letterboxing, and both recorded role 3
StartHost direct UIX queries returning the stock resource qualifier,
followed by successful original UIX asset open and genuine target-mode
DWM full presents. Subsequent StartHost queries returned normal metrics.
The unfolded app list responds to horizontal and vertical swipes; the
cover All apps button works at the lower-right corner. Calculator+ opens
at the full target size; 9×6=54 on the unfolded mode, then 54+8=62 on the
cover after a normal shutdown, with working edge touches and state
retained. Reports record 1387 unfolded and 1469 cover Android posts,
respectively. This is native reboot-based reflow, not live switching.
Stock startup was separately verified. **Remaining:** the actual Windows
status and navigation bars are missing in both target modes. The app
contents fill the panel, but Chrome layout is not yet correct.

Lab30 hypothesis: the logged DWM LogicalResolution Width/Height reads
occur *after* original ShellChromeAssets is opened. During only this
one-boot trial, allow those exact read-only DWORD queries from direct
ShellChrome or ShellChromeAPI callers to see actual dimensions once
that original stock data asset is open. Do not write to the hive, change
resource selection at bootstrap, alter other callers, or change any
security decision. `layoutselector` measures whether the narrow call
chain was reached, the value supplied, and the original asset readiness.
Require actual status/navigation visibility and input on both shapes,
with the already-verified app reflow remaining intact. If the bars remain
missing, collect the observed call classification rather than assuming
the registry value is the whole cause.

**Lab30 Mac result, measured.** Stock remains functional. On the inner
mode, `layoutselector 4 1968 1 1` and `layoutselector 5 2184 1 1`
prove the intended direct ShellChrome queries after asset readiness
received actual dimensions. The next requests were two attribute probes
of ShellChromeAssets1968x2184 (successful verified sibling metadata)
and two ordinary file opens of the same missing name (0xC0000034).
No `resource` retry row was emitted. Start and native output still work,
but the bars remain absent. Thus the changed query is also a resource
selector, not a standalone layout API. The next candidate retains those
queries only as an experiment to see whether the correct asset family can
be loaded through ordinary read-only file semantics. `assetopen` records
access, share, options, attributes and EA-present flag; `assetgate`
records the exact refusal stage and generation. For the one-boot trial
only, FILE_ATTRIBUTE_NORMAL may accompany FILE_OPEN, since it is ignored
for an existing read-only file. No other access, sharing, options,
verification or mapping restriction changes. Do not retry an access
failure or grant write, execute, delete or backup intent. If this is not
the refused condition, use the measured reason rather than loosening
checks indiscriminately.

**Lab31 Mac result, measured.** Stock boot and bars work, inner native
Start and full frames remain functional, but native bars are absent. Both
missing asset opens recorded `assetopen 2148532352 5 131168 0 0` and
`assetgate 7 1`: GENERIC_READ | SYNCHRONIZE | FILE_READ_ATTRIBUTES,
FILE_SHARE_READ | FILE_SHARE_DELETE, synchronous nonalert/non-directory
plus FILE_DISALLOW_EXCLUSIVE (0x20000). Microsoft documents that the
latter requires checking write access only if FILE_SHARE_READ is absent;
here the caller explicitly includes FILE_SHARE_READ. Lab32 recognizes
this exact ordinary read-shared option in the one-boot eligibility test,
while preserving the actual call flags, normal ACL/sharing checks,
unchanged data digest and subsequent image validation. The nonboot trial
remains unchanged; opens lacking read-sharing or with write-sharing,
write/execute/delete access or other unsupported options still fail.
This is a candidate, not evidence that the bars are restored.

**Lab32 Mac result, measured.** The expected exact verified sibling
read now succeeds (`resource 1 0 1 0`). However the full native Start
screen continues without status/navigation chrome. Real target scanout
and normal stock boot are intact. An ordinary file open is not enough:
UIX may still choose a missing internal layout qualifier. DWM performed
several more direct UIX HORZRES/VERTRES queries after its first confirmed
present. In Lab33, test a stable installed UIX qualifier for just those
post-present direct DWM calls during the one-shot generation. Other callers,
StartHost after its bootstrap, actual display configuration and scanout
remain unchanged. Numeric `chromequalifier` rows prove this branch was
used. This is a bounded compatibility experiment; reject it if the actual
layout is distorted or the bars remain absent. No Windows asset is edited
and no access, image, or signature checks are changed.

**Lab33 Mac result, measured.** The added qualifier branch was never
reached: every later DWM `uixquery` had direct=0, not direct=1. The
observed file retry again succeeded, but bars remained absent. Remove
that unused experiment rather than changing more display responses.
Lab34 adds read-only diagnostics in both stock and target modes:
`capcaller` (cap index, first and second non-GDI known module category,
confirmed generation; 0 unknown, 1 UIXMobile, 2 ShellChrome, 3
ShellChromeAPI, 4 MobileUI, 5 UIXRender, 6 dwmmobile, 7 dwmcore, 8
mobileshellcomponents, 9 dwm executable). `assetsection` (directory,
UIX flag, allocation flags, protection, actual status) and `assetmap`
(directory, UIX flag, image flag, protection, actual status) distinguish
opening the file from successfully mapping its bytes. No addresses,
handles, private file names, or new permissions are recorded. No
behavioral change from Lab32; compare stock and native mode before
further changes.

**Lab34 Mac result, measured.** The stock and alternate DWM create and
map both original data assets with status 0. The alternate fallback
also creates a section (`assetsection 1 0 285212672 2 0`) and maps it
(`assetmap 1 0 1 2 0`) successfully with the original requested flags.
No security/image failure is indicated. In both stock and alternate,
all six later capcaller queries were class pair 2,2 (ShellChrome inside
ShellChrome), while the direct UIX bootstrap was class 1,4. Lab35 tests
only that known two-frame Chrome caller after a confirmed alternate
boot with installed-family values. The actual panel, ordinary DWM,
StartHost and other app queries remain genuine. `chromecap` records
acceptance. This isolated experiment may produce incorrectly placed
bars if these are physical layout queries: require real screen-edge
placement, control operation and Start/app reflow; a visible but
misplaced bar is not a pass. No asset, signature or permission change.

**Lab35 Mac result, measured.** All six targeted ShellChrome cap
queries returned the installed family pair; the actual native Start
screen is still full-size, but bars remained absent. Revert that
unproductive change. Lab36 instead exposes the verified restart-based
layout as an explicit action while Windows is running on the other
shape. A single-use request is tied to the current connection and
consumed only on orderly `x 0` shutdown while closing; a timeout,
crash, stale message or unsolicited restart cannot initiate that boot.
After normal shutdown, the existing single-drive cleanup and startup
path still applies. No shape change is automatic, no image is reset,
and the dialog explicitly warns that native chrome is missing.
This improves the actual transition workflow while the shell-specific
layout investigation remains open. Test Stock→inner→cover→inner with
real app state and stock recovery before considering default behavior.

Each kernel start gets a new Android drawing surface, native window and
reader identity. A retired reader cannot publish to the new surface.
If the one-shot panel asks for a restart, Lab stops for inspection before
the next ordinary stock start. Never use the live or Calculator+ trial
during this test.

At generation 1 the registered compositor may look up a missing data
asset through the verified sibling rule, including a metadata probe.
The mode must match the boot profile. Ordinary guest permissions, sharing,
hash checks and image validation still apply. No file is installed,
renamed or patched. A matching file does not guarantee that its UIX
constants fit the panel.

1. Confirm the existing drive, completed setup and stock Start after
   updating Lab in place. Enable **Record display samples** only.
   First prove two ordinary stock boots separated by normal Turn off.
   Require distinct android boot IDs, fresh presenters, increasing posts
   and copies with interaction, visible Start and correct Calculator+
   input on each. The current Kernel preview adds android followed by
   boot ID, frame width, height, generation and successful native buffer
   posts for that descriptor. Posts do not prove the content is Start.
   Stop on any failed recovery. Turn off and keep the Fold open in portrait.
2. Select **Start Windows at Fold size once** in Lab settings. Check
   1968×2184 in the confirmation. Keep posture fixed. A failed or frozen
   shell is possible. Save Kernel or Previous before restarting. Use Turn
   off if necessary, then normal Start. Do not reinstall or clear data.
3. Require a new manager, target **bound** and full presenter rows at
   generation 1, increasing copies, matching drawn dimensions, uncropped
   Start, navigation and all-apps, circular controls and edge touches.
   Record Calculator+ menu DIP bounds and 42 + 1. A 492×546 effective
   panel at 400% still loses space to shell insets. Do not require an
   exact app height. A large Android surface alone fails.
4. In the filtered report, shellmode gives width, height and cache result
   (0 absent/unavailable, 1 not stock, 4 stock pair observed unchanged).
   selector shows Width (4) or Height (5) followed by stock match
   (1 yes, 0 other, −1 missing). termination gives cause, guest PID
   and status. Causes 1/2 are critical process/thread, 3 a lock death
   (last field is a lock mask), 4 a driver failure without PID/status,
   5 a compositor exit. Missing events cannot exclude a failure.
   assetstat records a verified metadata fallback. Check actual asset,
   uixasset and resource open results separately. Stock output is recovery only.
5. Turn off and use normal Start to verify stock recovery and retained
   data. Only after an inner pass try the same sequence on the cover
   at 1080×2520. Check the actual panel percent, touch edges and vertical
   coverage. Always end with normal stock boot.

## Can Continuum serve the inner screen?

**Decision for this pack.** Keep working on one live internal panel for both
postures. Consider a separate external desktop only as an optional future
presentation. It cannot remove the cover bars and does not give the inner
screen a touch-first phone shell.

[Microsoft's Continuum design](https://learn.microsoft.com/windows-hardware/design/device-experiences/continuum-phone)
keeps the phone active and gives a second display its own desktop Start
menu. The user cannot drag windows between them. External pen and touch
are unsupported in that specification. A touchpad on the phone or a mouse
drives the external pointer. Mapping touch to mouse would lose direct
touch semantics. The [UWP developer guidance](https://blogs.windows.com/windowsdeveloper/2015/12/07/optimizing-apps-for-continuum-for-phone/)
describes SizeChanged, different interaction modes, apps that opt out and
single-instance behavior with exceptions for deliberate multi-view apps.
Launching an app on the external screen does not establish that an existing
view and unsaved state will return to the phone.

### Read-only checks on the authorized build 15254 pack

Run locally against an already authorized pack, without extracting or
uploading it. The command reads the index. It checks seven expected
paths for this particular layout and requires one nonempty file per path.
It does not parse arbitrary manifests, verify code or change any settings.

```sh
cargo run --locked --manifest-path crates/w10m-pack/Cargo.toml --bin w10m-pack -- dock-files "$PACK"
```

On SHA-256 `699642fe3120616318868dd790d2729b856e0faeaf6e6513431a5ec1a80624f9`
six paths matched. The command exited 1 for missing
`c/Windows/DockingController/DockingController.exe`. A separate read of
the package manifest confirmed that exact relative executable for
Windows.DockingController. A shortcut, localized .mui and icons remain.
The indexed MobileProjectionManager and DisplayManager DLLs exist in
both system directories. The native MobileProjectionManager imports
ShellComponents_DoProjectionTask from ShellChromeAPI, which exports it.
This proves parts of the projection stack survived. It does not establish
a working dock controller or rule out every automatic docking path.
The pack index cannot describe later user changes to an installed drive.

The full image profile selects DOCKING. The core profile drops
Microsoft.Shell.Docking* and Microsoft.MS_DOCKING.*. The upstream
[image analysis](research/01-image.md) lists 39.8 MiB removed for
Continuum. Changing a recipe cannot restore missing files in an installed
image. Do not transplant an executable, force registration or toggle a
feature flag to stand in for missing components.

The emulator independently blocks this route. In dxgk.cpp,
GetDisplayConfigBufferSizes and QueryDisplayConfig describe one internal
path, one source and one target. The two mode records describe the same
path. In misc.cpp, EnumDisplayMonitors emits one monitor. The scanout,
present gate and panel input share one display. Lab21 replaced its handle
and still had only one output.

### Reversible experiment order

1. Keep Lab22's existing manual control and stock boot unchanged. If only
   stock sources return, compare selected-object matches with shared opens
   and releases before changing primary selection. For a successful target,
   require the actual full commit and compare guest window, visible and
   XAML root bounds before and after it. A host viewport or a DPI change
   alone cannot pass. Keep the last confirmed frame until a complete
   replacement arrives. Cancel old contacts and map new input only to the
   committed generation.
2. The included W10M.Calculator (Calculator+) is the upstream project's
   own ARM64 XAML app. Its source offers a lawful observation point for a
   later opt-in test without modifying Microsoft code. In apps/common/app.hpp
   fit() reads window and visible bounds. In apps/calculator/main.cpp the
   root SizeChanged handler compares width with height. Only a wider root
   shows history alongside standard keys. Both raw Fold panels are portrait.
   Check actual content dimensions after insets, key positions and retained
   arithmetic state rather than requiring history on the right. Independently
   check Start, navigation and an authorized third-party app. Calculator+
   cannot establish Microsoft Calculator or shell behavior.
3. For a future dual-output experiment require a lawfully complete image,
   a supported dock activation path and an independent second source, target,
   monitor, mode list, presentation queue and input focus. First verify two
   simultaneous, distinct live frames. A clone, a renamed monitor or two
   references to one allocation fail. Verify external Start and the original
   internal Start separately. On disconnect, retire only external input and
   surfaces and require a fresh internal frame and restored app state.
   Keep this disabled without those prerequisites.
4. Final phone-mode acceptance requires cover → inner → cover, using the
   available parent after insets at every step. Check all four edges,
   uncropped controls, preserved circles and text proportions, distinct
   guest layouts, touch accuracy, no unused bands and no Windows restart.
   Full 1080×2520 and 1968×2184 at 400% would give 270×630 and 492×546
   effective pixels before insets. At 300% the cover would give 360×840.
   These are design calculations, not verified scale settings. A scale
   that needs a restart cannot be used as the live fold mechanism.

## Why it is not just a SurfaceView resize

The Android app currently boots the known working 1440×2560 guest mode. The upstream [graphics notes](research/07-graphics.md#11-the-real-mobileui-towards-m6) report missing resolution-specific UIX shell resources at 1080×2400, and later report the same failure at 1080×1920 and 720×1280. The supplied Windows image contains only the 1440×2560 shell resource set. A working `z width height` protocol and `resize_screen` in the kernel are not proof that the Mobile UI compositor can re-create its primary surface or resolve missing resources. See the later mode-reporting and primary-selection changes below.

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

### What the mode transition actually signals

The phone driver generator (`kernel/tools/phone_answers.py`) lists imports
that already return a constant or nothing on this Windows edition. That is
where `DwmAsyncNotifyDisplayModeChange` comes from. Calling this import as
though it were a registered callback would provide no evidence of a receiver.
The phone compositor registers without a desktop DWM port. Mobile navigation
windows are DirectComposition visuals registered by CoreUIComponents, outside
the desktop HWND tree.

During a pending Mobile transition, an old confirmed primary presented by the
registered compositor receives [STATUS_GRAPHICS_PRESENT_MODE_CHANGED](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-erref/596a1078-e883-4972-9bbc-49e60bebca55).
This reply requires a present. It cannot wake an idle compositor. Lab20 observed a retry with old-sized allocations.
[SetDisplayMode](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/d3dkmthk/ns-d3dkmthk-_d3dkmt_setdisplaymode)
selects a matching primary allocation on the device for the one advertised
mode. Check device ownership, format, pitch, extent, generation and registration
before accepting the switch. A rebind while a present waits invalidates that
submission. Startup retains the existing single-mode compatibility path.
A timeout restores host metrics and retained pixels. It cannot restore a
process that exits on missing resources.

For desktop windows the owning queue now handles a fit and
[WM_DISPLAYCHANGE](https://learn.microsoft.com/en-us/windows/win32/gdi/wm-displaychange)
through sent messages. Superseded work is discarded, including a queued
notification if the mode changed again while the window was being fitted.
This does not deliver a Mobile CoreWindow size event.

### Live display notification on the kernel test host

Static interoperability inspection of the authorized build 15254 image
identified a second path alongside the optional DWM call. The phone
win32kbase mode path updates session WNF state `0x41c61629a3bc5835` with
zero bytes even when that optional call is unavailable. DisplayManager
queries and subscribes to this state. Its callback enters the same refresh
routine as monitor arrival with a different reason. DisplaySettingsHandlers
also subscribes. The inspected DXGI subscription used a **different**
state. No DXGI signal or device arrival is inferred or synthesized.
UIXRender imports render-target creation, destruction and monitor handle
update from dwmmobile. Those imports do not establish a live rebind.

The standalone kernel test host requires both `POCKETNT_DISPLAY_PROBE=1`
and `POCKETNT_LIVE_MODE_NOTIFY=1`. Android explicitly removes the latter.
Only after a registered build 15254 compositor supplies a complete picture
can a real change through the existing `z` protocol publish the empty
invalidation. The host checks the latest generation after arranging the
display and releases the user lock before publishing. A timeout restores
the old geometry with a new generation and another invalidation. Startup,
repeated identical dimensions and a superseded queued notification do not
publish. Lab uses a separate one-shot command. Automatic switching remains off.

For the isolated compositor control below, capture these numerical
`[panel]` records. Publication alone is insufficient. Compare the subscriber
and presenter PIDs with the initial compositor and check timestamps across
the same session. The WNF stamp is **not** a mode generation.

| Event | Fields after the event name |
| --- | --- |
| watch | last seen WNF stamp, subscribed event mask |
| invalidate | raw width, height, generation, publication success |
| received | WNF stamp, payload bytes delivered to the process |
| requery | old allocation generation, pending generation returned as mode changed |
| modes | width, height, generation returned to the manager |
| rebind | width, height, pitch, newly bound allocation generation |
| commit | full width, height, allocation generation, full-frame marker, current ticket |

An idle compositor may receive a notification without trying an old
present. `requery` is expected only if it tries one. `received` shows a
guest subscription read, not completion of its callback. Require the
actual new-sized primary and full copy, unchanged process identity, live
app state, new bounds and edge hits. The synthetic tests check message
shape, cancellation, timeout and frame gating. Lab20 confirmed a WNF read. DXGI
re-enumeration and MobileUI resource selection remain unverified.

### Read-only resource check

With an authorized local pack, run from the repository root.

```sh
cargo run --locked --manifest-path crates/w10m-pack/Cargo.toml -- shell-assets "$PACK" 1440x2560
cargo run --locked --manifest-path crates/w10m-pack/Cargo.toml -- shell-assets "$PACK" 1080x2520
cargo run --locked --manifest-path crates/w10m-pack/Cargo.toml -- shell-assets "$PACK" 1968x2184
```

This checks the pack index checksum and unique nonempty ShellChromeAssets
file entries in System32 and SysArm32. It does not load code or verify UIX
contents, signatures or every dependency. The checked pack with SHA-256
`699642fe3120616318868dd790d2729b856e0faeaf6e6513431a5ec1a80624f9`
matched only the startup pair among these three. Do not rename resources
or assume a different aspect ratio can reuse the same Constants.uix.

| Requested pixels | Computed scale | Estimated effective pixels |
| --- | --- | --- |
| 1440 × 2560 | 400% | 360 × 640 |
| 1080 × 2520 | 300% | 360 × 840 |
| 1968 × 2184 | 400% | 492 × 546 |

Effective dimensions above are calculated before any shell insets. No shell
bounds have been measured. The request, compositor enumeration, bound primary
and full present are separate log events. A generation tag cannot establish
exclusive ownership of shared framebuffer memory during a concurrent Android read.

Only on a disposable authorized guest with compatible resources, compare
the live `z` request with those events. Withhold the producer first and
verify timeout without a new marker. Then capture a fresh full frame per
generation, actual Start tile layout, Calculator bounds and retained result,
edge taps and unchanged process identity on both transitions. Keep automatic switching off until the shell survives this test.

### How the original shell selects resources

A separate read-only inspection of the pack above checked the selected
blocks and examined PE imports, resource names and identifiers in memory.
These are static observations. The index command alone cannot reproduce
them, and no guest code ran during inspection.

* ShellChrome references `ShellChromeAssets%dx%d.dll` and imports both
  UIXMobile resolution queries and ShellChromeAPI application-resolution
  queries. UIXMobile also references `ScreenResolution` in asset paths.
  On one traced initialization path, ShellChrome gets application
  resolution width and height, stores both and formats that exact pair
  into the library name. ShellChromeAPI first queries the Width and Height
  values under `Software\Microsoft\Shell\LogicalResolution` and falls
  back individually to GetDeviceCaps HORZRES and VERTRES. ShellChrome also
  contains a writer for those values. The traced LoadLibraryExW failure
  returns an error without trying another family in that loader. This
  does not establish whether the initial pair is cached across a live
  change or refreshed by another caller. Keep the original selection
  mechanism and observe attempted opens before relying on a fallback.
* Both copies of `ShellChromeAssets1440x2560.dll` have 195 RCDATA names
  each. In each copy 150 have scale qualifiers, 15 apiece at 100, 125,
  150, 175, 200, 225, 250, 300, 350 and 400 percent. Their `CONSTANTS.UIX`
  includes portrait and landscape identifiers and references to smaller
  sizes including 720×1280 and 1080×1920. Neither Fold size appeared there.
  A qualifier inside the file helps only if the loader reaches that file.
  The [observed 1080×1920 resource failure](research/07-graphics.md)
  names a different ShellChromeAssets library.
* With today's `panel_detail::metrics`, 720×1280 at 200%, 1080×1920 at
  300% and 1440×2560 at 400% all yield 360×640 effective pixels. These
  calculations do not measure DPI during the historical failures.
  Matching effective bounds is insufficient evidence for asset selection.
  All eleven available scale steps on the startup panel preserve 9:16.
  Neither 3:7 nor 82:91 can be reached by uniform scaling alone.

### Separating resource selection from layout

On 15254, the inspected UIXMobile path starts from GDI HORZRES and VERTRES.
It also reads UIX resolution overrides and PixelsPerViewPixelOverride.
The ScreenResolution selector recognizes a finite set of sizes. Only
1440×2560 selected the 1440x2560 label. The rotated 2560×1440 case selected
1080x1920. Both Fold pairs fell through to 480x800. This describes a
qualifier, not proof of a file open. ShellChrome separately formats the
application pair as described above. One logical-size writer divides by
scale, multiplies back and truncates. No independent resource-only switch
was established. Freezing GDI or registry dimensions could freeze real
layout too. No such overrides are made.

MobileUIRes has a ResizeViewContainer path and CoreUIComponents has visible
bounds change handling. Their existence does not establish an external
resize contract for another process's app. A desktop WM_SIZE is insufficient.
The test below keeps real mode metrics available to the guest and changes
only the response to a narrowly defined missing resource open.

**Standalone ARM64 test kernel only.** With the project NDK and Rust
aarch64-linux-android target, run
`kernel/scripts/build-resource-test.sh /tmp/standalone`. The output is
`pocketnt-resources`, separate from the normal APK staging path. The
Lab kernel links the same verifier but strips both standalone switches. Use a
private disposable 15254 test drive with the inspected pack, never the
installed phone guest. Compare the live notification test above first
without and then with `POCKETNT_RESOURCE_FALLBACK=1`, keeping
`POCKETNT_DISPLAY_PROBE=1` and `POCKETNT_LIVE_MODE_NOTIFY=1` in both.
Begin at stock 1440×2560 with a confirmed manager full frame. Try
`z 1080 2520`, then `z 1968 2184`, then the cover again. Stop on the first
timeout, exit, missing controls or wrong input. Return to stock via
`z 1440 2560` if responsive. A new stock session without the option
disables all retries. A timeout cannot revive a terminated compositor.

Only the registered compositor on these two live sizes can retry a
missing ordinary read of ShellChromeAssets or UIXMobileAssets for the
current size (also UIXMobileAssets480x800 for the default qualifier).
Existing files and access failures always win. No write, execute, delete
or write-sharing requests qualify. Retry the true 1440x2560 sibling in
the same directory through normal NT access and sharing checks. Keep its
real name, check its exact size and SHA-256 on the opened descriptor and
reject a stale generation. Both families in System32 and SysArm32 have
zero entry point, zero SizeOfCode and no executable sections in this
image. No file is edited, added, bundled or persisted by this lookup.
Loader checks still apply. An incompatible loader request, cached module,
different caller, missing inner qualifier or another asset family can
still prevent reflow. A resource open is never a mode commit.

**Android measurements.** With sampling enabled the current Kernel
preview includes up to twelve distinct consecutive viewport measurements
per connection. Fields are parent width/height, content left/top/width/height
after visible system bars and cutout, measured child width/height, proposed
width/height (0 0 outside bounds), and the Android-drawn frame width/height
and generation. The keyboard is excluded from the proposal calculation.
Measurement alone sends no request. The drawn frame records host drawing only. Require a
guest commit and visible layout and state evidence separately. With no
insets a 1968×2184 parent fits a 1229×2184 child while still proposing
1968×2184. The fixed 1440×2560 guest remains the touch coordinate space.

### Isolating layout from a display change

Use a disposable, authorized native ARM64 Android 12+ guest with 4096-byte
pages, an independent data directory and no user state. Keep the working
installation untouched. Run the following controls separately.

1. **Desktop layout.** Keep a desktop connection at `z 1440 2560`. On a
   second connection use `v <hwnd> 720 1280`, then `v <hwnd> 1080 1200`,
   then the first size again for a synthetic resizable desktop window.
   Compare client rectangles, WM_SIZE, corner hits and a retained counter.
   Require unchanged panel dimensions and generation. This exercises
   [fit_window](../kernel/src/win32k/view.cpp) without changing UIX family.
   The phone's app containers are DirectComposition visuals in the shell.
   ShellChrome imports ResizeViewContainer, but a desktop HWND fit gives
   no evidence that this shell path ran.
2. **Original app layout.** In a consenting test UWP app record
   [RawPixelsPerViewPixel](https://learn.microsoft.com/en-us/uwp/api/windows.graphics.display.displayinformation.rawpixelsperviewpixel),
   CoreWindow bounds, visible bounds and SizeChanged. A supported
   [TryResizeView](https://learn.microsoft.com/en-us/uwp/api/windows.ui.viewmanagement.applicationview.tryresizeview)
   request is in effective pixels for the calling view only. Record a
   refusal as such. Even a successful return requires observing the event
   and resulting bounds. It grants no control over Start or Calculator.
   Desktop window DPI starts at 96 in `window.cpp`. At 400% the effective
   monitor query in `misc.cpp` returns 384 for an aware caller and 96
   for an unaware caller. Record the API and awareness with each sample.
3. **Same family.** Only if ordinary guest settings support a reversible
   live change, hold 1440×2560 fixed and try 400% → 350% → 400%. Expect
   about 411.43×731.43 effective pixels before insets at the middle step.
   Log requested and successfully opened asset basenames, orientation,
   scale and actual app bounds at each step. A guest-supported rotation
   at fixed scale would separately reveal whether the family changes
   across orientation. Swapping the raw dimensions with `z` is a different
   experiment. The one-boot trial now reports current and suggested
   scales independently. No working live scale setter sequence
   has been established. Stop if a restart is required.
4. **Compositor.** Before changing the phone shell's mode, isolate DWM
   with a continuously updating test surface in a disposable session.
   The [existing gradient fixture](../kernel/tests/gfx/dwmhost.c) samples
   dimensions at startup, so its static picture cannot satisfy this test.
   Withhold presents to exercise timeout, then during active production
   check for mode-change status, fresh enumeration, a newly bound primary
   of the requested size and a full generation-specific marker before
   the three-second deadline. Repeat on return and verify DWM PID and
   start time. An idle presenter may never see a mode-change return.
   Only after resource selection and this sequence are verified should
   the original shell undergo the live acceptance test above.

### Native baseline and the original Settings selector

The physical Fold test with Display Probe at `fe39f8d` reached Start. On
the 1080×2520 cover, the registered manager submitted full 1440×2560
frames with 5760-byte rows. Panel queries returned 400% current and
suggested, and the aware effective DPI query returned 384. The final
allocation field in that probe is the allocation generation. Only the
last field of enum, bound, full and partial records indicates registered
manager status.

Calculator kept 42 on the 1968×2184 inner screen. The approximately
1229-pixel-wide picture and bars match fitting a 9:16 panel. Edge input
produced 43, preserved on refold. There were 160 baseline and 172 final
cumulative samples. No independent inner trace was captured. Later
allocations from unidentified processes do not establish a scanout change.
The original per-site sample limits also prevent inferring a stopped
producer from missing later rows.

Read-only inspection of the pinned pack found the phone Settings manifest's
`ms-settings` registration, the phone executable's `ms-settings:display`
identifier and the Display page descriptor. DisplaySettingsHandlers and
the Settings resource index contain selector, Apply, Cancel and reboot
identifiers. Wireless-monitor cycling has its own identifiers. These
observations establish a reason to test the phone UI. They cannot tell
whether this guest exposes a control or applies changes live. In particular,
the kernel reports the calculated scale as current, and unimplemented
display configuration setters return STATUS_NOT_IMPLEMENTED. Never write
a preference directly or call a private shell export to force an outcome.

The follow-up with the original Display Probe reached the native slider
via Action Center → All settings → System → Display. The thumb stayed at
the left edge. Neither drag nor tap established a pending change. Cancel
left the page unchanged. There were no visible percentages or ticks. The
42 additional numerical samples included configuration and panel reads
and unrelated allocations. No scale range was recorded by that build.

### Read-only scale range experiment

Static inspection of the pinned image's DisplaySettingsHandlers caller
identified a source query via DisplayConfigGetDeviceInfo with signed type
−3 and size 32. It copies the adapter LUID and source ID from the display
path. On success it reads signed minimum, current and maximum offsets at
bytes 20, 24 and 28. It filters the available steps before picking the
slider position. Its 12 scale factors match the virtual panel table.
Failure skips this range calculation. This is a build-specific ABI
observation, not a public Windows guarantee. WinDroid previously rejected
this query. The physical session has yet to confirm that this was the
slider's blocker.

Only the disposable Scale Probe can opt in. It answers for the active
adapter and source 0 using the same relative range as GetCurrentDpiInfo.
The guest still owns the UI and any further filtering. All setters and
the fixed startup mode are unchanged.

**One read-only test after separate device authorization.** Use the new
WinDroid Scale Probe APK only. Skip the earlier Scale Probe build. Its
one-time signer cannot update this one or vice versa. Leave both Lab and
Display Probe untouched. Scale Probe needs its own fresh setup, 5.5 GiB
usable internal storage before installation and 5 GiB afterward. Use
Download image only with rights to the image. Leave all setup decisions
to the user.

1. In Scale Probe's Android settings enable **Answer display scale range
   queries** before starting Windows, or turn Windows off normally after
   setup, enable it and start Windows again. The switch affects the next
   session only. Turning it off and starting again restores the old refusal.
2. After setup record a checkpoint. Visit Windows Settings → System →
   Display once. Record the initial thumb location, available labels
   and whether Apply/Cancel appear. Do not move the thumb or press Apply.
3. Record another checkpoint. In Scale Probe's Logs → Kernel → Copy preview,
   correlate the two mark/copies pairs with Settings process events. Look
   for `range 32 -9 0 1` at 1440×2560, ideally from role 4 or 5. This
   describes 100% through 450%, with the suggested 400% selected before
   UI filtering. It does not predict a particular slider width or tick count.
   A non-left initial thumb plus this response supports the missing-read
   explanation. A successful reply with an unchanged slider calls for
   investigation of downstream filtering and UI binding. No range row is
   inconclusive. A checkpoint request does not acknowledge delivery.

Rows begin with monotonic milliseconds, Android PID and image role. Roles
4 and 5 denote SystemSettings.Phone and SystemSettingsBroker. Host
checkpoints use role 0. Compare rows within one kernel session only.

| Event | Numerical fields |
| --- | --- |
| mark | checkpoint, raw width, raw height, calculated panel percent, requested generation |
| copies | checkpoint, last registered presenter PID, allocation generation, full count, partial count |
| range | packet size and signed minimum, current and maximum step offsets |
| rangefail | packet size and reason (1 disabled, 2 wrong size, 3 adapter, 4 source, 5 no panel, 6 buffer access) |
| resource | Resource retry, directory, UIXMobile flag, generation, unsigned NTSTATUS |
| asset / uixasset | ShellChromeAssets / UIXMobileAssets file open, directory (1 System32, 2 SysArm32), width, height, unsigned NTSTATUS |
| lookup | preference category, value present during lookup (0 or 1) |
| store | preference category, guest set-value operation status as unsigned NTSTATUS |
| unknowninfo | unrecognized display information type and size |
| setdevice / setconfig | refusal status for the corresponding unimplemented setter |

Preference categories are mobile scale (1), legacy app scale (2) and
logical resolution (3), logical width (4) and logical height (5). No
value contents or registry paths are copied. The asset sample only matches
exact system resource names with bounded dimensions. A successful file
open does not prove a UIX resource loaded. A missing sample may mean a
cached module or a different lookup path.
A store status alone proves neither persistence nor adoption. Sample limits
apply. Checkpoints are limited to 16. A PID or allocation generation change
starts new copy counts. With the same identity and generation, a higher full
count demonstrates fresh full submissions after startup. A marker alone
never increments the counts. A fresh frame still cannot prove effective
layout. That requires actual changed guest bounds and state preservation.

### One-reboot scale trial

The Scale Probe at `780842e` populated the original phone slider. The
Settings broker queried `range 32 -9 0 1`. Dragging one step left moved
the thumb from x592 to x320 on the cover. Cancel and reopening restored
x592. No numeric tooltip was captured. The same presenter made 121 more
full and 60 more partial submissions between checkpoints 3 and 4. Neither
panel dimensions, scale nor generation changed. This verifies staging and
cancellation only.

The phone's internal display handler has a commit path for a changed step.
It submits a 24-byte source request (type −4, signed step relative to
suggested), then can request shutdown even if that operation failed. The
[stock Lumia procedure](https://www.windowscentral.com/enable-four-columns-start-screen-lumia-950)
also requires a reboot. A separate Start tile setting would confound the
layout comparison. Leave it unchanged.

**Scope.** WinDroid Scale Trial (`io.github.janbures.scaletrial`) has a
fresh sandbox and a disposable test signature. Neither Lab nor the installed
Scale Probe can receive this APK as an update. Keep both intact. Require
5.5 GiB usable before installation and 5 GiB after. Use the normal authorized
image flow. The user handles all setup decisions.

This diagnostic implements a volatile next-boot preference. It never writes
a persistent guest override. A confirmed 1440×2560 session with the range
read enabled can be armed for three minutes after setup. The original
Settings or Settings Broker may request −1 (350%) for source 0 of the active
adapter. Offset 0 cancels the preference. No other offset is accepted. A
successful change gives Windows three minutes to request an orderly reboot.
Only that reboot transfers the step to the next session. Android also
checks the originating session link, local opt-in and completed setup.
Cold launch, recovery restart and any further reboot use the 400% default.
An active trial cannot arm a second one. This is a diagnostic restriction,
not an implementation of arbitrary Windows scale persistence.

**Native acceptance.**

1. Enable range queries before boot. Finish setup, save work and return to
   Start. Capture Start and a fixed Calculator view, including app bounds
   and controls. Check the initial panel, presenter and a full copy. The
   initial checkpoint should show 1440×2560 at 400%.
2. In Android Scale Trial settings confirm **Arm one scale change**. Check
   the latest `arm 1 1` in Logs → Kernel → Copy. An old row, missing row or
   `arm 1 0` is insufficient. Disarm and stop if anything is unclear.
3. In this guest only, use Windows Settings → System → Display. From the
   known default move exactly one detent left. If a value appears require
   350%. Stop on unexpected UI. With a controlled guest restart authorized,
   use Apply and the original Windows restart confirmation. Do not force
   restart if Windows does not request one. Disarm if abandoning the trial.
4. Check Previous for `request -4 24 -1 0 0`. Fields are type, size,
   offset, decision and unsigned NTSTATUS. Decision 0 means accepted,
   1 closed, 2 malformed or unsupported, 3 adapter, 4 source, 5 panel,
   6 offset, 7 caller, 8 inaccessible buffer. A restart alone proves
   nothing about acceptance.
5. Require a fresh Windows session. Check Kernel for `panel 1440 2560
   350 400`, a 350% checkpoint and a full successful 1440×2560 submission
   by the new compositor. Check `range 32 -9 -1 1` on reopening Display.
   An aware effective DPI query should read 336 instead of 384. Compare
   actual Start and Calculator layouts and edge input at the same Android
   viewport. The 411.43×731.43 effective extent before insets is a prediction.
6. Shut down Windows normally, then start it again. Verify 400%, offset
   zero and restored layout. On failure preserve the diagnostic reports
   before restarting. Never use Lab as the recovery target.

Generation counters restart with the guest. Never interpret a new compositor
after boot as a live mode change. Changing effective density at 9:16 cannot
fill both Fold aspects. A same-session solution still requires a supported
display notification, compatible UIX family, re-enumeration and rebinding,
a new-sized full present and retained shell and app state.

### Dedicated Mac emulator baseline

[Measured Dec 31] Android API 34 AOSP native arm64-v8a with 4096-byte pages
booted on Apple Silicon using Android Emulator 37.3.10, and Lab25 installed
and unpacked its image. The emulator process itself exited at the start of
Windows with `hvf_handle_sys_reg: sys reg 0x30e41a unhandled`; the same exit
recurred with `cortex-a57,pmu=off` and the attempted software acceleration
option (the latter still logged HVF). The syndrome identifies the ARM64
PMCCNTR_EL0 cycle counter. Physical Android provides SIGILL, and PocketNT
already substitutes CNTVCT_EL0 in that handler. An emulator-only trial now
changes only the matching ARM64 MRS instruction in private executable
mappings, excluding recognized literal data. It preserves the register,
files, page protection and existing guest. The standard kernel behavior
on physical Android is unchanged. The Mac baseline remains unverified
until Windows displays real Start and accepts input; do not infer a fix
from Android itself booting.

### Native boot and restart loop on the Mac

[Measured Dec 31, Lab36] In an isolated ARM64 LineageOS 23.2 QEMU guest
with the configured Windows drive retained, the explicit orderly restart
control completed stock → 1968×2184 → 1080×2520 → 1968×2184. Windows
presented the full selected dimensions, and Calculator+ retained the
result (69 then 77) across the two native transitions. Stock recovery
returned to Start with original status/navigation bars. Both alternate
modes still lack those bars. These are boot-time changes, not live reflow.

[Proposed control, Lab37] A one-time 1080×1920 boot is available only
from the matching full Android viewport while Windows is off and the
sample-only profile is enabled. This standard 9:16 resolution is a
control for the missing bars: compare it with stock and the two native
Fold dimensions. No live resize or restart target is added; the original
read-only resource access, sharing, file verification and generation
checks remain in force. Results are not yet measured.

[Measured, Lab37] The canonical control reached Start and Calculator+ at
exactly 1080×1920, 300% (360×640 effective pixels). The guest bound and
presented 1080×1920, stride 4320; Android reported identical dimensions and
no letterbox. Calculator+ retained 77. The original status/navigation bars
were still absent; ordinary stock recovery restored both bars. The initial
DWM direct UIX calls had returned 1440×2560 while the panel reported 300%;
the actual 1080×1920 Chrome selector and verified ordinary sibling load
succeeded. This excludes unfamiliar aspect ratio alone as the explanation.

[Proposed Lab38 control] On only the canonical boot, DWM's direct initial
UIX queries use the actual 1080×1920 instead of the bootstrap family. This
isolates the possible early DWM geometry mismatch. StartHost bootstrap and
both Fold boot modes remain unchanged; ordinary resource checks remain intact.
No alternate boot or live mode was added. Results are not yet measured.

[Measured, Lab38] Canonical DWM bootstrap saw the actual 1080×1920 panel,
then requested the missing ShellChromeAssets1080x1920 through the ordinary
loader. The metadata probe succeeded but the open asked for execute access,
which the verified data-only fallback rejected. DWM terminated before a
first frame. Stock recovery passed; the unaffected native inner mode still
booted. This diagnostic is reverted, not broadened. Neither access nor
image verification is changed. The historically missing resource family
remains a real limitation, even at standard 9:16.

[Measured comparison] Native inner top-edge gestures did not open Action
Center, but the same gesture on stock did. Both displayed the original
Navigation bar settings page with the same two options (vibration and
double-tap to turn screen off), both Off; stock had the original bars and
its Start button worked. No guest settings were changed. This suggests
missing shell behavior rather than a user-visible toggle or mere host fit.

[Proposed Lab39 diagnostic] Report only the bounded rectangular successful
work-area queries and changes requested by the three known shell/Settings
process roles. These are ordinary existing results, not a new layout
policy; absence of samples does not prove anything about CoreUI visible
bounds. Also refresh the explicit panel action label/availability when the
Android settings-window dimensions settle, preserving its confirmation and
single-use restart semantics. No new mode or guest image changes.

[Measured, Lab39] The Android settings action correctly refreshed across
canonical → inner dimensions, hid at unsupported 1080×2000, then restored
at inner. Stock → inner → cover orderly restarts still produced exact full
frames and preserved Calculator+ result 77. Calculator+'s read-only root
size was 360×568 DIP on the 360×640 stock panel (72 DIP reserved), 492×522
on the 492×546 inner panel (24 reserved), and 360×816 on the 360×840 cover
panel (24 reserved). The extra 48-DIP stock bottom inset is absent on both
native modes; the top inset stays despite the missing status bar contents.
No work-area samples appeared on any profile, so that instrument is retired.
Android Back returned from Calculator+ to the genuine Windows app list.
Android intercepted a physical Meta key and opened its own app drawer;
returning to WinDroid preserved the active Calculator+ view and result.

[Proposed Lab40 test] The active experimental Fold boot exposes a separate
explicit settings action to send the same VK_LWIN down/up already used by
keyboard forwarding. No new input protocol, fake bar, automatic replay or
stock behavior change. It may be useful for app navigation while Chrome
is absent, but is not a native bar fix. A visible Start response is required
before calling this useful; no result yet.

[Measured, Lab40] On both native Fold-sized boot modes the explicit Windows
Start key returned from Calculator+ to the real Start screen. Reopening
Calculator+ kept its result (77); numeric report retained a single shell
mode and full native frames, no guest termination. This is a working
short-term keyboard navigation alternative, not a restored status/navigation
bar or proof of live resizing. The control was hidden when Windows was off.

[Proposed Lab41] Preserve the verified Start shortcut and explicitly test the
standard Windows Search key and Windows+A through the same guest keyboard
path. Microsoft documents Start/Back/Search hardware buttons for Windows
10 Mobile (<https://learn.microsoft.com/en-us/windows-hardware/drivers/gpiobtn/button-behavior>);
Windows+A is a desktop shortcut, *not* verified for this guest. Each action
uses a fixed key sequence with reversed release order. No new input protocol,
automatic replay, fake bars, or guest configuration changes. Require visible
original guest response before retaining either test as a useful fallback.

[Measured, Lab41] On the native inner panel, Search and Windows+A each left
the original Start screen visible; no visible Search or Action Center
appeared. The guest continued presenting full native 1968×2184 frames and
shut down normally. Remove both unsuccessful test actions; retain the
verified temporary Start shortcut and ordinary Back. This is not a fix
for the original shell chrome.

[Proposed Lab42] Test an explicitly armed, one-shot live transition between
the two exact native Fold boot panels on the existing configured emulator.
The new distinct native-session flag does not enable the stock viewport
trial and does not change initial asset selection or file-access policy.
The requested target must differ from the confirmed full source, and both
must be exact supported panels. The existing generation, owner, mode
notice, whole-frame and timeout guards remain; the return targets the
original captured native source, not 1440×2560. No automatic modes or
persistent preference changes. A full new-generation guest frame, actual
app layout and input/retained state followed by a confirmed return are
necessary evidence; host tests alone cannot establish native reflow.

[Measured, Lab42] Native inner boot and Calculator+ result 77, 492×522 DIP
were confirmed. The Android cover-sized viewport offered the new explicit
trial and the request was consumed, but all four timed screenshots retained
the original letterboxed view. The report contained the request checkpoint
and the original generation-1 compositor frames only; no live mode row or
new-generation frame was observed. The original guest still responded to
the Calculator menu, with the same result and DIP bounds. Normal shutdown
succeeded. This was not an actual live resize or a demonstrated rollback.

[Lab43 fix candidate] Source inspection explains the absent live row: the
socket host enters session_init before calling boot and never reaches the
assignment of g_config.build from ntdll; the launch-local build is zero.
Pass the actual build alongside the successful registered-compositor copy
in the existing session probe, resetting with producer/generation/build.
The host uses this recorded build for the existing verified-profile check;
all exact panel, ready, WNF, checkpoint, generation and presenter checks
remain. Bounded numeric livegate reports show which condition refused a
request, without process paths or user input. No file-access or resource
policy changed. Actual reflow remains to be tested.

[Measured, Lab43] The corrected native trial was accepted with
`livegate 0 2 15254 2 1`. The real target invalidation was published and
the registered compositor made one retained source flip 19 ms later.
No new target/source allocations or requery were observed. After 3.05 s
the original native source was requested and freshly presented on return
generation 3, phase Restored. Calculator+ responded to its original menu,
still showing 77 and 492×522 DIP, without guest restart. Safe rollback
is now proven on the native-source trial, but target reflow is not.

[Proposed Lab44] Change only the exact native-source trial: return the
existing mode-changed status immediately on the first stale source
present instead of keeping the 750 ms stock grace window. Lab43's single
retained frame yielded no subsequent requery or allocations, so this is
a controlled test of that one handoff. Preserve the historical stock
grace window, actual primary selection, file and resource validations,
full-frame gate, target dimensions, source return and no auto replay.

[Measured, Lab44] At 233997 ms the accepted cover request published the
mode change; the compositor actually received WNF stamp 1 at +1 ms,
enumerated 1080×2520 and queried matching source/target paths at +2 ms.
The first stale flip returned mode-changed at +22 ms. A valid original
allocation was selected again, triggering the protected source retreat
at +28 ms. WNF stamp 2 was received and source generation 3 restored.
The menu reopened on the original Calculator+ with result 77 and
492×522 DIP. No native target-sized frame or allocation was seen. This
proves notice delivery and real target enumeration, not a live layout fix.

[Proposed Lab45] Compare ordinary primary selection and display-mode-list
requests at boot and during the live trial with bounded numeric caller
classes (DXGI, D3D11/WARP, DWM, MobileUI, UIX, etc.). Count-only and
short-buffer mode-list requests are distinguished from actual list
retrieval, alongside the current mode and ticket. Record numeric
scanline/rotation arguments only when the documented selection structure
is readable, and the query type/size/ticket of actual DWM display-device
queries. No addresses, unknown module names, or stack strings are kept.
The public contracts are described in [D3DKMTSetDisplayMode](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/d3dkmthk/nf-d3dkmthk-d3dkmtsetdisplaymode)
and [D3DKMTGetDisplayModeList](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/d3dkmthk/nf-d3dkmthk-d3dkmtgetdisplaymodelist).
This instrumentation changes no selection, presentation, rollback,
resource validation or authorization behavior; actual test pending.

[Measured, Lab45] Signed code 45 on the isolated Mac ARM64 Android guest
booted at 1968×2184. Calculator+ retained 77. At 212987 ms the explicit
cover-size live request was accepted. The registered compositor received
its notice at +1 ms, then queried the matching 1080×2520 paths, source
name, preferred mode, monitor identity, target name and target base type.
At +16 ms, the old primary returned mode-changed and was selected again:
`modecaller 1 2 3 15 2`, `modeargs 1968 2184 1 1 2`. The boot path had
`modecaller 1 2 3 7 1`, also D3D11/WARP/DXGI, but the live path additionally
included DWMCORE. No registered-compositor mode-list requests were sampled.
The protected source retreat occurred at +21 ms and phase 5 at +24 ms.
The actual Calculator+ menu responded afterward, preserving 77 and
492×522 DIP. No target frame committed. Normal shutdown preserved the
image; Android restored its inner-size viewport and the test VM stopped.

[Code review] The observed documented display-device queries already
return the current preferred mode and the internal target technology;
mode-list retrieval also derives from the current panel. No incorrect
response was identified by these samples. Microsoft documents that
[ResizeTarget](https://learn.microsoft.com/en-us/windows/win32/api/dxgi/nf-dxgi-idxgiswapchain-resizetarget)
does not resize existing swap-chain buffers; that requires
[ResizeBuffers](https://learn.microsoft.com/en-us/windows/desktop/api/dxgi/nf-dxgi-idxgiswapchain-resizebuffers).
The existing mode-change status alone has not caused DWM to select a new
primary here. This is a distinct unresolved compatibility problem, not
proof that the visible path or the notification is incorrect. Do not
alias a previous allocation to the new geometry. A separate next gate is
wider acceptance of native restart-based display with unmodified Windows
applications, beyond Calculator+; preserve the normal stock boot.

[Proposed Lab46] Windows Mobile's documented hardware-button behavior
([Microsoft](https://learn.microsoft.com/windows-hardware/drivers/gpiobtn/button-behavior))
assigns the task switcher to a held Back button. The existing Android Back
path already forwards VK_BROWSER_BACK as ordinary guest input. Add an
explicit one-second hold test beside the proven Start shortcut, only for
a running native Fold boot, with the key release owned by that session.
Reject concurrent holds and release before normal shutdown; a timer
cannot send a key to another guest or release a newer hold. No automatic
input replay, fake task switcher, resource changes or stock-mode changes.
The original switcher must visibly appear and switch between two actual
Windows apps before the action is useful. If not, remove the test.
This is not a substitute for restoring the original status/navigation
bars or Action Center. Mac validation remains pending.

[Measured, Lab46] On both exact native restart modes, the original Windows
Photos application opened Collection and Albums and responded to taps.
Album text wrapped to two lines on the cover versus one on the inner.
Original Microsoft Calculator (not Calculator+) evaluated 7×8=56 on the
inner and 9×6=54 on the cover. Start and All apps were usable via the
existing temporary Start shortcut. The long Back test did not visibly
open the original task switcher on either; edge gestures showed neither
Windows navigation/status bars nor Action Center. Cover display report
confirmed a 1080×2520 guest primary and full frame, stride 4320, and a
matching Android child/parent with 2587 frame posts. App-list search
accepted forwarded keyboard typing and filtered to Settings; opening
Settings, selecting System and Back to the Settings root worked. However,
focusing the app-list search left the touch-keyboard area blank. Stock
recovery showed the normal status/navigation bars and the actual Windows
QWERTY keyboard on focus of the same search field. Thus a visible native
SIP is not established by successful forwarded text. Stock and alternate
boot shut down normally. No physical Fold changes.

[Proposed Lab47] Remove the unsuccessful long Back test. Retire Lab30's
post-resource-open logical-resolution **query override**, which did not
restore any original chrome and induced a missing resource-family lookup.
Keep the genuine selector read and existing temporary resolution journal
behavior; don't change the registry or any authorization, image, mapping,
resource-file verification, bootstrap qualifier, live resize or allocation
gates. The earlier Lab29 already lacked bars, so this cleanup alone is
not a predicted shell fix. Investigate actual FingerKB/HWRPanel/InputHost
and MobileUI call paths as documented in [input research](research/08-input.md#the-on-screen-keyboard-needs-a-keyboard-that-is-enabled).
The enabled-keyboard data is already functional in stock mode on this
same configured guest; don't modify it to address this regression.

Compare stock and alternate boot, with a display checkpoint immediately
before tapping the original app-list search. Collect bounded numeric rows:

| Event | Values |
| --- | --- |
| shellcap | GDI cap index, actual value returned, known Chrome/input caller bitmask, checkpoint |
| chromereg | logical resolution preference index, actual bounded DWORD (0 absent/out-of-range), caller bitmask |
| chromemodule | exact known system module code, operation (1 open, 2 map), returned status |

Codes 1–11 are FingerKB, HWRPanel, InputHost, InputLocaleManager,
TextInputFramework, MobileUI, ShellChrome, ShellChromeAPI, UIXMobile,
UIXRender, MobileShellComponents. The mask uses bit (code−1), limited to
nine observed frames. Unknown names, paths, raw addresses and registry
contents other than these exact dimension preferences are not reported.
Separate GDI budgets before/after checkpoint; these records do not
influence the actual results. Require real keyboard appearance, typing
and erasing with visible guest keys, dismissing the keyboard, and the
original status/navigation bars, app switcher cards and Action Center on
both panels. Forwarded keyboard input or app reflow is not shell parity.

[Measured, Lab47] Positive stock control: touch QWERTY typed `e`, erased it
and dismissed using the real Back bar. Photos and Calculator both ran;
holding the visible Back control produced genuine recent-app cards and
selecting Calculator returned to that app. Top-edge swipe opened actual
Action Center. On cover and inner the same search focus reserved a blank
SIP area; original bars remained absent. Native Start and app list still
filled each target (cover 1547 and inner 1183 Android frame posts).
Observed known module opens/maps all succeeded identically in all three
profiles, and both actual ShellChrome width/height reads returned
1440×2560 in each. The failed post-open override is gone. No missing-family
ordinary retry was sampled. The direct initial DWM UIX qualifier calls
(mask 288) received 1440×2560 in all three, but the immediately following
HORZSIZE query returned 65mm in stock, 52mm in cover and 88mm in inner.
Later FingerKB/UIXRender mask 513 received true physical metrics
65×115, 52×121 and 88×98 mm. Later ShellChrome masks 64/576 saw the
true target pixel dimensions. No native post-checkpoint GDI cap query
was sampled. Each report was collected before an orderly guest shutdown.

[Proposed Lab48] Test the measured inconsistent initial DWM UIX qualifier
metrics: when the existing exact, one-boot, pre-first-present direct UIX
path returns the stock family's pixel dimensions, also return its measured
65×115mm physical size for the same direct HORZSIZE/VERTSIZE query.
These are the documented [GetDeviceCaps](https://learn.microsoft.com/windows/win32/api/wingdi/nf-wingdi-getdevicecaps)
physical screen metrics. Scope to DWM bootstrap only; StartHost and
all later FingerKB, ShellChrome, general app and true panel metrics are
unchanged. No file, registry, permission, image, live or presentation
change. This tests a specific mixed-geometry observation, not proof
that the physical-size query is the sole shell bug. Require native full
frames and real visible touch keyboard/chrome with gesture and key
interaction; check both alternate modes and stock recovery. Revert this
additional bootstrap response if it does not help.

[Measured, Lab48] Signed build 48 on the same isolated ARM64 Mac VM.
Native inner and cover both reached real Start; original bars remained
absent and the original app-list search again reserved an empty keyboard
region. Both reports prove that the intended bootstrap branch ran:
`uixquery 4 65 1 1 0` and `shellcap 4 65 288 0`. Later mask 513 kept
88×98 mm (inner) and 52×121 mm (cover). Full frames matched the requested
1968×2184 and 1080×2520 sizes, with 1180 and 1632 Android frame posts at
report collection. Stock recovery showed original status/navigation
bars, working touch keyboard, `e` search, erase and actual Back dismissal.

A different app supplies a crucial visual positive control. Notes+
1.0.20 uses the documented [InputPane](https://learn.microsoft.com/uwp/api/windows.ui.viewmanagement.inputpane)
Showing/Hiding events and VisibleBounds in `apps/common/app.hpp` to fit
its page; it starts with a blank editor. Tap the blank editor, no text
entered. Native inner toolbar moved from preview y=498 to y=330 (492×546
preview), cover y=713 to y=424 (324×756 preview), leaving a blank black
region below in both. Stock toolbar moved from y=464 to y=241, but the
real QWERTY keyboard rendered underneath. Thus the UI receives a real
keyboard occlusion/layout change, yet the keyboard visual is missing
in the native modes, not merely an unfocused Start search field. At the
Notes+ focus each DWM report has a post-checkpoint caller mask 1
(FingerKB), caps 88/90 = 96 in all profiles, 8/10 = actual pixel dimensions
in each profile. The known module outcomes and stock selector values
remain equivalent. No content entered or saved in Notes+. All sessions
shut down normally. The stock guest and existing disk remain usable.

Lab49 retires the unsuccessful Lab48 extra physical bootstrap terms and
keeps the existing narrow stock-family pixel bootstrap. Focus further
investigation on ordinary guest visual composition and layout resource
selection, not changing keyboard enablement, expanding fabricated GDI
metrics or loosening any access, execution, identity or image controls.
Do not treat input occlusion or successful app rendering as proof that
original overlay visuals are drawn. A documented, app-scoped status-bar
visibility request could later distinguish visibility state from visual
output; it requires a lawful build and the actual guest response.

[Proposed Lab49 diagnostic] Sample actual copied display geometry after an
explicit checkpoint only, after the registered DWM producer's successful
copy. A 32-bit mask describes intersection with four column centers and
eight rows at 1, 12, 37, 50, 62, 75, 87 and 99 percent of height, rather
than an inaccurate bounding box of disjoint dirty regions. The `damage`
row is checkpoint, frame width/height, current-copy mask, union since
checkpoint. Bit `row*4+column` is set only for a point included by a real
clipped copy rectangle. No pixel values, window titles, memory addresses,
input or resource paths are read or recorded. This is coverage at sample
points, not a proof of every pixel or of visible content. The first four
copies and later newly covered points are sampled up to 16 per checkpoint;
geometry resets on producer/allocation/build change, budget does not.
No sampling on the normal non-probe path, and no effect on copy behavior,
allocation validation, resource or access controls.

For matched Notes+ comparisons, open blank Unsaved/Untitled editor, record
checkpoint just before touch focus (don't enter or save text), capture it
once reflowed, compare masks in the keyboard region and the actual image.
If bottom points are copied yet the screenshot remains blank, focus on
how original guest visuals are produced or composed, not a missing whole
frame copy. If only the upper content is copied, investigate guest dirty
regions and presentation invalidation. Stock positive control must render
and respond through real guest keys, native aliasing must not be interpreted
as a fix. Preserve stock recovery and orderly guest shutdown.

[Measured, Lab49] The signed diagnostic APK was installed in place on the
same isolated ARM64 Mac VM. Both native profiles reached Start. With
Notes+ blank editor focused immediately after the explicit display
checkpoint, the toolbar again reflowed from y=498 to y=330 on the inner
492x546 preview, and from y=713 to y=424 on the cover 324x756 preview.
The keyboard area remained black. The first sampled damage mask was
268435200 on inner (1968x2184) and 268435440 on cover (1080x2520); three
successive recorded copies then reported 4294967295, meaning every one
of the 32 sampled points (including those in the blank keyboard region)
was covered by actual successful DWM copies in each profile. The full
strides were 7872 and 4320 respectively; Android frame post counts were
1036 and 1558. No text was entered or saved. This does not prove that the
underlying Windows visuals were generated or that every pixel was copied,
but the blank areas are not explained by missing dirty-copy coverage at
these points. Prior Lab48 stock Notes+ focus rendered a visible keyboard;
the Lab49 stock control below was run after host migration. Both native sessions shut down
normally, and the isolated VM was powered off before host migration.
[Measured, Lab49 Surface stock control] The original ARM64 Android guest's
cold disks and UEFI variables were copied with matching SHA-256 digests
and clean qemu-img checks. Native QEMU 11.2.0 WHPX booted the existing
Android 16 configuration on the Surface Pro 11th Edition with 2048 MiB
and two vCPUs. Android reported arm64-v8a, 4096-byte pages and enforcing
SELinux. Lab49 and the installed v0.7.6 Windows image were retained;
normal Windows boot reached genuine Start and navigation/status bars.
The identical blank Notes+ focus test moved the toolbar y=464 to y=241
and rendered the original visible QWERTY keyboard. The actual damage
masks after checkpoint 1 were 4294967295, 4294967295, 16777200, and
4294967295, all with cumulative mask 4294967295; the frame was 1440x2560
at stride 5760, 170 Android posts at report collection. No note content
was entered or saved. In stock and both native profiles, the copied
coverage spans the keyboard area; only stock contains the visible
keyboard. The evidence supports a Windows-side visual-composition
investigation rather than host dirty-copy coverage changes. It does not
establish exactly which guest component fails to produce its visual.
[Proposed Lab50] A narrow app-scoped probe in Calculator+ 1.0.14 calls the
public [StatusBar.ShowAsync](https://learn.microsoft.com/uwp/api/windows.ui.viewmanagement.statusbar.showasync?view=winrt-28000)
and [ApplicationView.ShowStandardSystemOverlays](https://learn.microsoft.com/uwp/api/windows.ui.viewmanagement.applicationview)
only when the corresponding menu option is pressed. The verified original
image's metadata confirms IStatusBarStatics/GetForCurrentView, IStatusBar's
async Show and OccludedRect, and IApplicationView2/3 public interfaces.
The menu exposes the actual call/completion HRESULT, before/after status
bar occlusion size, suppress/full-screen flags and visible app bounds.
The operations do not change global settings, access, licensing, or the
primary display, and are not themselves a shell fix. Compare the same
explicit calls on stock and both native restart sizes, visually inspect
whether real status/navigation chrome appears after the menu is closed,
and record failures as failures. Preserve the existing calculator state
and restore normal shutdown. The APK changes only own Calculator+ program
and versioned manifest, with unchanged existing icons and resource PRI.
Built on the Surface with native LLVM/LLD 23.1.8 using private, verified
Windows image metadata and import symbols; no original Windows files
are checked into the repository. Actual guest execution is pending.
[Measured, Lab49 Surface paired native controls] The identical blank Notes+
editor on the migrated Surface VM rendered Start and the app list at
1968x2184 (400%) and 1080x2520 (300%), with no original top or navigation
bars. The focused editor changed toolbar y=498 to y=330 (inner 492x546
preview) and y=713 to y=424 (cover 324x756 preview), yet the keyboard
remained black. Checkpoint masks were respectively 268435200 and
268435440, followed by three full 4294967295 masks in both profiles.
Strides were 7872 and 4320. This reproduces the Mac behavior on the
Surface without relying on host-specific native samples. No note was
entered or saved. Both guest sessions shut down normally.

[Measured, Lab50 Surface] The signed APK installed in place preserving
the configured v0.7.6 image and Calculator+ result 77. All three profiles
reached actual Start and Calculator+. Stock showed its genuine status
and navigation bars; neither native profile did. A first stock app-list
attempt accidentally launched News and Android terminated the WinDroid
process for LOW_MEMORY in the 2048 MiB VM. The image was retained, stock
boot was retried once, and subsequent single-gesture/wait/inspect steps
successfully opened Calculator+ and finished the matched measurements.

| Profile | StatusBar call / completion | Occlusion size before > after (DIP) | Overlay HRESULT | Suppress / fullscreen | Visible bounds (DIP) |
| --- | --- | --- | --- | --- | --- |
| Stock 1440x2560 | 0 / 0 | 360x24 > 360x24 | 0 | 0 / 0 | 360x568 |
| Inner 1968x2184 | 0 / 0 | 492x24 > 492x24 | 0 | 0 / 0 | 492x522 |
| Cover 1080x2520 | 0 / 0 | 360x0 > 360x24 | 0 | 0 / 0 | 360x816 |

Each request was explicit and separate; after closing the menu, neither
native view drew the original status or navigation bars. The cover
occlusion changed despite no visual change; this is stronger evidence
that the request reached the app-view state, not evidence that the shell
composed the bar. Stock status was already visible. The standard overlay
call is specified for a full-screen application; all three views reported
not full-screen, and the stock call did not change visuals. Its successful
native no-op is inconclusive, not proof of navigation bar behavior.
Rectangle origins were not recorded. No guest settings, notes or
calculator state were altered. Both native and stock sessions shut down
normally, and Android was powered off after restoring the inner viewport.

[Proposed Lab51] Keep the documented app-scoped status request and add an
explicit reversible Hide/Show cycle based on the last completed request.
Record integer-DIP rectangle origins as well as sizes, before/after
occlusion and current visible bounds. Add an explicit app-only fullscreen
enter/exit action using the verified original IApplicationView3 API and
test the existing overlay call only when the view reports fullscreen.
Report the actual HRESULT and accepted boolean, never set persistent
windowing preference. Test stock hide/show and fullscreen exit as positive
visual controls and compare both native modes. If the stock fullscreen
request is declined, its overlay call remains inconclusive. The operator
must restore status shown and exit fullscreen before stopping; no global
settings or access controls change, no fabricated guest visual. These
are app-level observations, not a claim of whole-shell repair. Public API
references: https://learn.microsoft.com/uwp/api/windows.ui.viewmanagement.statusbar
and https://learn.microsoft.com/uwp/api/windows.ui.viewmanagement.applicationview.tryenterfullscreenmode .

[Measured, Lab51 Surface] All three profiles started and actual Calculator+
1.0.15 rendered at their genuine bounds. Show, Hide, Show each returned
0/0 (start/completion). Stock status bar genuinely disappeared and returned.
Both native profiles reflowed the app's header and controls identically
when the bar's occlusion was removed or restored, but the bar never drew.

| Profile | Status rect shown / hidden (origin, size in DIP) | Visible bounds shown / hidden |
| --- | --- | --- |
| Stock | 0,0 360x24 / 0,0 0x0 | 0,24 360x568 / 0,0 360x592 |
| Inner | 0,0 492x24 / 0,0 0x0 | 0,24 492x522 / 0,0 492x546 |
| Cover | 0,0 360x24 / 0,0 0x0 | 0,24 360x816 / 0,0 360x840 |

All accepted Enter FS (S_OK, true, FS1), resulting in full visible bounds
360x640, 492x546, and 360x840 at 0,0 respectively. Stock displayed its
genuine nav-bar tutorial, with the persistence checkbox untouched, while
native modes did not. ShowStandardSystemOverlays returned 0 while FS1
and had no visual effect at either recorded time in all three modes.
Stock bottom-edge swipe visibly revealed actual nav controls but also
activated the disposable calculator zero key. The matching inner swipe
activated zero without nav; the proportional cover swipe left 77 and
revealed no nav. The test calculation 69+8=77 was restored on stock and
inner via genuine touch. All exited fullscreen with HRESULT0 and FS0;
stock restored the real status/navigation bars after settling, native
apps reflowed but still had neither. These are geometry/state controls,
not evidence of a shell fix. No persistent app or shell preferences set.
Guest power-off was orderly after restoring the inner Android viewport.

[Proposed Lab52, compositor evidence] Move the comparison below the
WinRT app API. In the opt-in display report, the registered DWM's normal
batch processing, channel commits, begin-frame, and frame-surface-update
operations record cumulative successful/failed returned call counts
without inspecting any input data or changing the call result. The host
emits chromework (checkpoint, batch-ok, batch-fail, commit-ok, commit-fail)
and chromeframe (checkpoint, frame-ok, frame-fail, update-ok, update-fail)
at the existing explicit checkpoint only. The counters may be sampled
while calls are in flight; use deltas over matched intervals, not a
claim that an individual call produced a particular visual. In addition
record at most 16 numeric chrometex shapes (checkpoint, width, height,
format, kind) from wholly successful allocation calls by registered DWM
within each checkpoint. No handles, addresses, payload, filenames, pixels
or user data. No change to driver logic, quota, authorization, file or
image handling. Absence of new textures is not absence of composition
(cached visuals may update in place). The goal is to distinguish failure
to submit/update from successful transport with absent shell visuals.
For matched stock/native controls use the explicit checkpoint before
a hide/show transition and again after the actual screenshot; repeat
with blank Notes+ focus. Check exact returned counts and shapes against
the same idle interval. Keep the unmodified stock and recovery boot.

[Measured, Lab52 Surface] The persistent signed APK was installed in place
and v0.7.6, Calculator+ result 77, and normal stock recovery were retained.
The stock and native cover profiles reproduced their distinct visual
behavior: genuine stock status and navigation bars; neither bar in cover.
Both successful Hide/Show requests changed the real app's occluded area
and visible bounds (stock 360x568 to 360x592 DIP and back, cover 360x816 to
360x840 and back). The same 20-second settle interval was used. Actual
checkpoint-to-checkpoint elapsed time includes UI interactions and capture.

| Profile / interval | Elapsed seconds | DWM successful frame/update delta | DWM batch/commit delta | Visual observation |
| --- | ---: | ---: | --- | --- |
| Stock Calc+ idle (1-2) | 46.461 | 96 / 96 | 0 / 0 | Status/nav visible, screenshot unchanged |
| Cover Calc+ idle (1-2) | 40.627 | 0 / 0 | 0 / 0 | No status/nav, screenshot unchanged |
| Stock Hide (3-4) | 48.767 | 89 / 89 | 0 / 0 | Actual status bar disappears |
| Cover Hide (3-4) | 48.748 | 143 / 143 | 0 / 0 | App expands, no bar |
| Stock Show (4-5) | 55.565 | 168 / 168 | 0 / 0 | Actual status bar returns |
| Cover Show (4-5) | 56.596 | 96 / 96 | 0 / 0 | App contracts, no bar |
| Stock Notes+ focus (1-2, separate boot) | 45.756 | 112 / 112 | 0 / 0 | Actual QWERTY keyboard, caret and reflow |
| Cover Notes+ focus (6-7) | 46.839 | 37 / 37 | 0 / 0 | Caret and reflow, keyboard area black |

All recorded frame/update/batch/commit failures were zero; no new
chrometex shapes were reported in these intervals. Registered DWM
batch/commit counts stayed 18/7 during Calculator+ in both profiles;
cover Notes+ entry increased them to 24/12 before focus. The two profiles
successfully composed frames on interaction, and prior damage tests span
the missing bar/keyboard regions. The native quiet control had no new
frame/update calls, unlike stock. That is consistent with absent shell
visual activity, but the counters aggregate registered DWM operations;
no individual visual can be identified, and early unforwarded returns
are not counted. No new allocation is not evidence that a retained
surface was absent. The focus run is on a different stock boot; compare
deltas, not absolute counters. No text was entered or saved. The final
stock Windows session and the isolated Android VM shut down normally
with the installed image and inner Android viewport preserved.

### Original resolution-independent names and keyboard family

Read-only metadata from the same authorized 15254 pack contains the names
`EnableResolutionIndependentLayout`, `DynamicResolutionEnabled` and
`SetChromeVisibleResolutionIndependentUIData`; UIXMobile also has resolution
and pixels-per-view-pixel overrides. These names do not establish an enabled
feature, registry setting, callable interface or function signature. An exact
lookup in the original SOFTWARE hive found none of the named overrides or
enable flags and no ResolutionOverride/ResolutionOverrideABTest key; the
existing Shell LogicalResolution Width and Height DWORDs are both zero.
UIXMobile exports ThemeSetSystemPhysicalScreenWidth, while ShellChromeAPI
exports SystemUI_ResizeViewContainer and MobileUIRes exports ResizeViewContainer.
No unsupported call or guessed registry setting is introduced.

FingerKBAssets1440x2560.dll is a distinct 32 KiB data library in the original
pack, with CONSTANTS.UIX and _DATATABLE.UIB resources. Lab 53 samples the
actual DWM attributes/open/section/map status (phase 0/1/2/3) for exact system
FingerKBAssets family names in all profiles, without changing file access,
selection, or fallback eligibility. This distinguishes a missing/failed
keyboard data family from a loaded keyboard whose visual tree is absent.
Compare stock and native at the same Notes+ focus checkpoint before changing
keyboard layout behavior. No protected library bytes are included.

### Native UIX geometry preference (next experiment)

Further narrow inspection identifies the exact original registry key
HKLM\\Software\\Microsoft\\UIX. The original UIXMobile startup routine opens
this key and reads ResolutionOverrideWidth, ResolutionOverrideHeight and
PixelsPerViewPixelOverride using RegQueryValueExW. The first two substitute the
GDI dimensions; the third is an integer percentage divided by 100. The stock
image has the UIX key but none of these three values. This is separate from
the ShellChrome ResolutionOverride/ResolutionOverrideABTest read path, which
passes Resolution and SelectedSeed to a telemetry event on the examined path,
not a demonstrated enable switch. EnableResolutionIndependentLayout occurs
as a length-tagged string in both original modules' compiled _DATATABLE.UIB,
not an established registry toggle.

Lab 54 stage: an opt-in one-boot native Fold profile transaction supplies
the actual width, height and computed native panel scale to the original
UIX setting. No existing entry is overwritten; an incomplete transaction is
rolled back. Only these three exact UIX values are session-volatile; stock
and 1080x1920 control boots remain unchanged. The original ShellChrome
selector and resource-load rules are unchanged. Report the configuration
result (0 absent key, 1 existing configured value, 2 committed, 3 error) and
actual DWM/Start reads for the three names. Compare to Lab 53, including
stock recovery, system bars, original keyboard, Start, and app geometry.
Do not infer success from the preference transaction alone.

### Lab 53 Surface paired keyboard result

The stock (1440x2560) and native cover (1080x2520) guest both loaded the
same FingerKBAssets1440x2560 family during DWM startup. Attributes, open,
section and map phases each returned success in both runs. Original chrome
module open/map events and both ShellChrome/UIXMobile family maps also
returned success. Stock Notes+ showed the actual keyboard upon focusing
the blank editor; native cover Notes+ showed a caret and displaced its
toolbar upward, but the reserved keyboard area remained black. Native
Start and the app list otherwise worked at the full cover dimensions,
with the native status/navigation visuals still missing. This excludes
a failed or missing initial FingerKBAssets load as the immediate cause;
it does not establish that the resource layout is appropriate at the new
geometry or that the original visual tree was created.

### Lab 54 Surface: real UIX geometry preference failed before Start

The signed in-place update booted the installed Windows image normally with
original stock Start and navigation. The subsequent native cover boot
committed all three UIX preferences and DWM actually read width 1080,
height 2520, density 300. The initial direct UIX GDI calls still returned
the stock 1440x2560 bootstrap dimensions. Shortly after the overrides,
DWM tried the absent ShellChromeAssets480x800 family four times
(OBJECT_NAME_NOT_FOUND), reported hard error 4032121176 and terminated.
The one-boot UI returned Windows is off, and the original drive remained
installed. No app or chrome validation is possible in that failed session.
This demonstrates why simply supplying native geometry at UIX initialization
is not sufficient; the resource selector must be kept separate from it.
There is no established independent selector setting. No loader, signature,
or access policy is loosened. Lab 55 isolates the original density setting,
without the dimension overrides, so the existing bootstrap resource choice
can be compared against visible chrome and actual native window geometry.
Only the exact density DWORD is session-volatile; the old name probes
remain for both dimension settings. Stock recovery is required.
Normal stock recovery was verified visually, with original Start and
status/navigation bars, and the same installed image. DWM and Start both
queried all three UIX values, each absent (actual 0, present 0). The stock
resource maps and all four keyboard-resource phases succeeded again.

### Lab 56 candidate: original UIX resource qualifier, not geometry

Read-only inspection of the original 15254 ARM64 UIXMobile startup routine
shows the packed width/height is stored before a distinct ScreenResolution
string is selected. Unknown size chooses the original 480x800 string;
the known native stock 1440x2560 label exists in the same routine.
The local-only candidate changes just the fallback selection to the existing
1440x2560 label while supplying the real width, height, density separately
as in Lab54. This is deliberately tied to the exact original image hash and
exact transformed image hash. It does not substitute a DLL, alter file access,
or change any code-signature or integrity validation. The normal guest loader
can reject a modified image; if so, restore and stop this candidate rather
than relaxing verification.

Before the explicit Fold one-boot launch, the Android application verifies
the user's exact local DLL, saves a private original copy, atomically writes
the exact verified transformed copy on the local drive, and restores the
original on ordinary shutdown or before any subsequent launch. Unknown image
or backup hashes fail closed for the experiment. No original DLL, compiled
resources or modified Windows file is published or bundled. A synthetic
fixture verifies transformation/rollback/foreign-image/mismatched-backup
behavior. Native boot, actual visible shell, app behavior, and live fold
switching are not established by this file test.

The original ThemeSetSystemPhysicalScreenWidth path uses a small enum and
writes UserPreferenceWidth under the existing Theme key; it is not an
arbitrary physical resolution setter. No speculative invocation is made.
The native UIX registry trial is armed only after the transformed local file
passes the exact target digest; a normal/standalone kernel boot does not arm it.

### Lab 55 paired result (density alone)

The signed update retained the installed v0.7.6 drive; normal stock Start
and original chrome appeared. On native cover, DWM and Start both read
the density preference 300 and no width/height overrides, and queried,
opened and mapped the installed 1440x2560 chrome, UIX and keyboard assets.
Native Start and app list filled the viewport; status and navigation
visuals remained absent. Blank Notes+ focus raised its toolbar and showed
a caret, but the reserved keyboard region remained black, matching Lab53.
Density alone does not restore the genuine shell UI. Normal shutdown was
confirmed and the signed local qualifier candidate is the next test.

### Lab 56 first Android startup attempt

Normal stock Windows boot succeeded in the signed Lab56 in-place update.
The one-boot native request returned to Android home before Windows began.
The application crash was an Android SecurityException from getFileStore,
the file-mode metadata check during preparation of the original backup.
No successful patch preparation or native geometry trial can be inferred;
the operation had not reached atomic replacement. Lab57 uses Android's
supported own-file stat/chmod operations solely to copy the existing
permission bits, with the same atomic replacement and exact digest checks.
Android file-operation denial becomes an ordinary failed trial with recovery,
not an app crash; no access rule or guest loader verification is changed.

### Lab 57 visual milestone and tablet Start experiment

The corrected local UIX qualifier candidate booted Windows natively at
1080x2520 and then 1968x2184. Genuine status and navigation bars appeared
at both dimensions. On cover the real All apps and Windows Start button
worked; the user viewed both profiles in a live desktop viewer. The
unfolded Start still has three medium tile columns across its full width,
so the tiles grow disproportionately. Switching profiles used normal
shutdown and restart, not live reflow. An inner edge gesture returned to
Android home; the app reopened normally at stock dimensions. No Java
crash exception was observed. Stock recovery showed original bars and the
bounded report showed DWM and Start read all three UIX values absent;
the app had completed its exact local-image restore preparation.
Native keyboard and Action Center interactions still need validation.

The real Start Settings page already has Show more tiles On. Local read-only
inspection identifies the exact original Start library's
HKLM Software\\Microsoft\\Shell\\Start TileColumnSize DWORD read/write.
The getter returns the read value and defaults/writes six when absent.
Six counts small tile columns (three medium). Lab58 temporarily tries
twelve small columns for the explicit inner profile, only after the
verified local UIX image trial is armed. The exact known 4/6 phone value
or absent setting is overridden for that boot; other existing values are
left alone and the original setting is restored by the volatile journal.
The phone cover and stock modes are untouched. Measure actual layout,
pinning semantics, navigation and visible touch target size; the getter
alone does not establish that the consumer supports twelve.

Continuum is a separate longer-term option for the unfolded display:
the authorized current pack is still missing DockingController.exe and
the virtual display driver enumerates only a single path and monitor.
Implementing a real second terminal/display and mapping input would be
distinct work; do not substitute a host imitation or fetch missing
protected components without an authorized full image.

### Lab 58 paired native shell result

The signed in-place update retained drive v0.7.6. Stock Start initially
rendered correctly. The explicit unfolded 1968x2184 boot filled the real
viewport and DWM/Start repeatedly read TileColumnSize=12 (DWORD; prior 6;
tilegrid result 2). The native tiles became approximately half their old
width. Original pinned coordinates stayed in the left six small columns,
leaving the right six blank. This is native grid capacity, not automatic
repacking. A useful tablet layout needs a genuine wide placement policy
that retains tile identities and does not overwrite the phone layout.

Both native profiles now passed genuine shell interactions: All Apps,
Notes+ text focus, onscreen QWERTY entry of one e and immediate erase,
Back dismissal, long Back recent-app card, Start button, and top-edge
Action Center (five quick actions unfolded, four cover). The original
phone cover layout remained six small columns and filled 1080x2520;
DWM/Start both read 6 after the inner experiment. In stock recovery the
original 1440x2560 chrome and tiles appeared, all three trial UIX registry
preferences were absent, and both DWM and Start read 6 again. All original
keyboard resource map phases succeeded. No text was saved, no pin changed,
and the guest was shut down normally. Restart-based profile transitions
are verified; live reflow, independent wide tile placement, Search and
Continuum still require work.

### Lab 59 tablet density candidate

The unfolded panel was previously modeled with the same 5.2-inch diagonal
as the original phone; this led to a 400% suggestion at 1968x2184 (492x546
logical pixels). For the gated native unfolded profile only, model an
8-inch diagonal using the existing angular-DPI calculation and supported
250% step, yielding approximately 787x874 logical pixels with the same
physical framebuffer. Use the same calculated metric for native UIX
registry preference, monitor queries, scale ranges and host checkpoints.
The original stock and cover profiles keep their original scale/size.
Host tests verify 250%, cache separation and cover/stock invariance.
Actual shell chrome, keyboard height, quick-action columns, Start and app
layout still need visual and touch validation on the guest.

### Lab 59 measured result

The signed in-place update booted stock Start and retained installed drive
v0.7.6. Native inner Start and all tested applications filled 1968x2184.
DWM and Start read the trial UIX density 250, and the actual monitor DPI
query reported 250/250 across observed process roles. Twelve small columns
remain available, with the original pins on the left side. Compared with
Lab58 at the same screenshot scale, the navigation bar shrank from 48 to
30 pixels; the actual text keyboard is shorter, leaving considerably more
editor space. All Apps rows and app toolbar/text are denser. Notes+ typed
and erased one e, Back dismissed the keyboard, long Back showed the real
recent-app card, and Start returned to the grid. The top-edge Action Center
still uses five columns: expanded 14 controls, rows of four, five and five.
This indicates a separate count/layout limit despite the real density change.
The next candidate should aim for seven columns while retaining existing
controls and correct touch actions; no synthetic overlay is acceptable.

The native cover boot retained effective 300%, six small tile columns and
four quick actions at 1080x2520. Stock recovery rendered 1440x2560 with
400% panel queries, six columns, and all three temporary UIX preferences
absent in DWM and Start. The app retained the same installed image.

### Lab 60 Quick Actions layout candidate

The original ShellChrome count setter publishes two DWORDs to the
Quick Actions and legacy QuickSettingElements keys. They are outputs,
not configuration inputs; QuickActionsDataModel reads the slot count and
falls back to four if absent. Its native provider uses observable vectors.
The original width selector returns either 4 or 5, and the count setter
checks the maximum and rejects negative values. The native layout names
are in the shared compiled UIX data table; the count is passed through a
UIX method rather than a fixed Android overlay. The nearby collection
update uses a runtime size and bounds checks. No independent proof of
seven-slot rendering or model behavior has been obtained.

The candidate is a reversible, exact-build local ShellChrome transform
only for the verified native 1968x2184 trial: update the width formula to
seven actions plus eight gaps, the wide return count to seven, and the
upper-bound validation to seven while retaining the original validation.
No code signature, access, resource verification or licensing check is
changed. The normal guest loader remains responsible for loading the
file. Both local trial files have separately verified digests/backups and
independent recovery attempts; unknown images are refused. No Windows
binaries or protected UIX resources are included in source or build artifacts.
The two generated count outputs and matching user pin-list operations are
journaled only for that explicit session so the phone layout returns.
Numerical quicksetting/quickstore samples report only the two known count
values, not any personal pin identities. Real expanded/collapsed layout,
all actions, correct native input and normal/cover recovery must be tested.

### Lab 60 pre-boot refusal and Lab 61 filename correction

The signed in-place Lab60 update ran ordinary stock Start and the original
four-action stock tray. The explicit unfolded attempt refused with a local
trial image missing exception before the guest started. No seven-slot
result can be inferred. The original extracted image retains the filename
ShellChrome.dll, whereas the new app trial initially used shellchrome.dll
on Android's case-sensitive filesystem. Ordinary stock Start recovered,
and drive v0.7.6 remains installed. Lab61 resolves only the unique
case-insensitive ShellChrome filename in the app-owned system directory,
rejects ambiguous matches and still requires the exact original digest.
The ordinary UIX file path and all native count changes are unchanged.
The local synthetic filename, transform, restoration and report tests pass.

### Lab 61 measured Quick Actions result

The persistent signed Lab61 in-place update from Lab60 retained image
v0.7.6. Normal Start rendered before the trial. The native 1968x2184
profile rendered at 250% with 12 small Start columns, and the original
Action Center displayed seven collapsed actions. Expansion displayed all
14 actions in two rows of seven. Tapping the actual All settings tile
opened Windows Settings; System > Notifications & actions showed its own
seven-by-two native Quick Actions arrangement. No action was toggled or
pin changed. Numeric samples included quickstore 2 7 1 0, quickstore 1 7 1 0,
and quicksetting 1 7 5 1 (the settings process read the seven-slot value).
The framebuffer report remained 1968x2184, stride 7872, and panel 250/250.
The phone cover boot at 1080x2520 rendered Start and the original four
collapsed actions. The subsequent ordinary 1440x2560 stock boot also
rendered Start and four collapsed actions. All three guests shut down
normally, the image was preserved, and the emulator was powered off.
This verifies the native Quick Actions layout and settings rendering,
not every action's function or live fold-to-fold resize. Wide Start
tile placement and Continuum remain independent work.

### Native Start tile placement experiment and projection foundation

On Lab61, the native unfolded Start screen accepted a normal long-press
on the Phone tile, followed by a drag into the first unused right-half
column (small column 6). After leaving edit mode, the tile remained on
that column, while the other visible pinned tiles retained their positions.
A second native edit restored the Phone tile to its original column 0,
row 0. No pin was added or removed. The guest and Android VM shut down
normally. This proves native placement beyond six columns, not automatic
repacking or persistent per-panel layout separation.

Read-only inspection of the original local image identifies a real
shared Start layout resolver, tile-grid model, position-change logic and
curated collection transformer in startmenu.dll and StartTileData.dll.
The original DefaultLayouts.xml has nine phone variants including three
stock eight-small-column layouts; the observed 12-column UI is wider
than those templates. Public WinRT tile APIs do not expose the global
position model in the installed metadata. The existing native persistence
path must be preserved; do not overwrite or duplicate the whole EDB or
reprovision an existing user just to arrange tiles.

A project-owned pure layout projection now validates a bounded top-level
layout, returns the original coordinates unchanged for the phone width,
and produces deterministic row-major, size/identity-preserving wide
coordinates with overlap checks. Test fixtures cover 6-to-12 expansion,
right-half use, less vertical extent, size/identity retention, input-order
invariance and rejection of invalid input. No guest integration exists
yet: an adapter must use the genuine native tile model (not a synthetic
Android overlay) and retain canonical phone placement plus user edits.

### Continuum display topology serialization foundation

Continuum is an independent external display experience, not a resized
phone viewport (Microsoft hardware design documentation:
https://learn.microsoft.com/en-us/windows-hardware/design/device-experiences/continuum-phone).
The present implementation has only one actual scanout, one D3DKMT source,
one HMONITOR, one PnP monitor and one terminal monitor/touch device.
The authorized image is also missing the DockingController executable from
its selected image profile. No protected files or registration workarounds
are introduced here.

The runtime QueryDisplayConfig and buffer-size queries now construct their
packets from a coherent internal display topology snapshot. Host fixtures
compare source/target/path packets against the previous internal format
at all three panel sizes. A separate synthetic two-output fixture verifies
independent source/target IDs, mode-index references, source origins,
non-overlapping monitor rectangles and topology ID (extended), and rejects
invalid external dimensions. The runtime still advertises exactly one
backed output; the second fixture is not a Continuum success.

Before advertising an external output, consistently supply its independent
framebuffer and flip/present routing, monitor handle and geometry, D3DKMT
source, PnP and TTM arrival, target identity, and input mapping, then test
native projection from the existing legitimately available Windows
components. Do not select an unbacked second path or mirror the phone and
label it Continuum. Keep the existing shell and stock recovery unchanged.

The D3DDDI_ALLOCATIONINFO public packet contains the source identifier only
for primary allocations; SetDisplayMode itself identifies the primary
allocation, not a source ID. WinDroid now retains a declared source on
that allocation and its ordinary shared/reopened representation. Unknown
and non-primary IDs stay unknown. Registered compositor-only bounded
sourcealloc/sourcebind/sourceflip samples contain numeric IDs and geometry
and preserve the existing bind/present decisions, so the real guest's
source associations can be verified before implementing independent
scanout. No extra source is advertised or accepted by this change.

### Lab62 measured source association

The persistent signed Lab62 updated the existing v0.7.6 drive in place.
Stock 1440x2560 (400%), native unfolded 1968x2184 (250%), and native
cover 1080x2520 (300%) each produced two declared primary allocations
and two bindings for source 0, plus eight sampled flips with both the
packet source and declared allocation source equal to 0. The real Start,
inner seven/14 Quick Actions and native Settings page, cover four actions,
and final ordinary four-action stock recovery all rendered correctly.
The guest and emulator were shut down normally. This validates the source
association used for routing, not a second output or live mode reflow.

### External scanout backing candidate

The explicit internal kernel preparation flag reserves an independent
1968x2184 external framebuffer with its own descriptor and present gate;
normal boots reserve an empty descriptor with no pixel storage. No Android
UI currently arms this flag. The secondary source has separate primary
binding and checked scanout routing, including matching declared and
packet source IDs, fixed mode/capacity checks, and dirty-region copies.
A secondary path is published only after the actual frame, monitor, PnP,
terminal, graphics, host and input facilities have all been prepared.
At this stage only frame preparation is implemented and the topology still
advertises one output. Host tests verify no partial publication, distinct
pixel planes, clipping, channel conversion and invalid buffer refusal.
The next steps are real device and monitor identities, display mode and
DPI queries, TTM registration, host descriptor selection and input routing.

### Independent external-output one-boot candidate

The subsequent source candidate adds distinct monitor and touch device
identities, source-specific enumeration, mode and DPI, terminal device
arrival/assignment, separate present clocks and validated source ownership.
The virtual desktop includes both monitor rectangles; work areas and
window maximization use the appropriate source, not a rescaled primary.

The Android Settings experiment is available only when Windows is off,
setup is complete, sampling is enabled, and the viewport is 1968x2184.
It starts the stock phone display plus the independent external output.
The host holds guest boot briefly until a compatible same-user renderer
negotiates the separate stream; a missing negotiation leaves stock only.
The secondary stream is not sent until its compositor has actually
presented pixels to its own buffer. Android keeps both frames, switches
to the external stream when it arrives, and offers a manual phone/external
switch in Settings. Touch gestures carry their source and generation;
the external screen has its own raw-input device and moment queue with
monitor-local physical coordinates and translated desktop pixels.
Normal boots have no external pixel backing, and the experiment never
automatically restarts into an external session.

Host tests cover source bounds, coordinate translation, independent
pixels and DPI, stream selection, stale-session rejection, one-boot
permissions and report redaction. Lab62 is the last verified installed
build. This source candidate still needs a successful APK build and
isolated guest test; it is not evidence that the Windows Continuum shell
is present or works. The authorized image lacks DockingController, so
if the actual Windows shell does not activate projection, retain the
failure as evidence rather than substituting a fake desktop.

For the isolated trial, first verify stock Start and navigation, then
shut down normally. Select **Start external display experiment once** on
the unfolded viewport. Verify actual external pixels and interactions,
then inspect the numerical report (externalstate, externalpresent,
externalinput and source association samples). A ready topology with no
source-1 present or no desktop shell is not a successful Continuum test.
Shut down, then verify ordinary stock recovery with the original drive.

### Lab63 measured external boot (Jan 1)

The signed persistent Lab63 installed over Lab62, retaining v0.7.6. A
normal stock boot showed the genuine Start and four Quick Actions, then
shut down cleanly. The explicit two-output boot exited automatically
before Start. The filtered report recorded the compositor's initial
1440x2560 DPI query, repeated display-info types -2 and -11 (2032 bytes),
and termination 5 / 29696 / 0xC0000374 (heap corruption), before any
sampled primary allocation or external present. No actual secondary
desktop or accepted input was observed. This does not isolate a cause.

A diagnostic follow-up records the negotiated facilities mask, published
monitor count, source/target query IDs and selected output geometry,
monitor enumeration, and buffer-size/path counts. Diagnostics are bounded
numeric samples, not guest log contents. The existing capacity check is
also paired with writable-range checks for the two-output query packet.
Do not declare Continuum working until the actual compositor presents
source 1 and the resulting native shell can be used.

### Lab64 and Lab65 measured display discovery (Jan 1)

Both signed persistent updates retain v0.7.6. Normal Start before and
after each one-boot trial was verified and the guest shut down normally.
Lab64 reports negotiated facilities 125, published 127, and actual DWM
monitor enumeration 1440x2560 (source 0) and 1968x2184 (source 1). The
compositor requests native display-info packets for both. In Lab65 the
native enumeration callback is observed on both outputs, each returning
continue=true and a valid-sized result during repeated enumeration.
The compositor obtains active-path buffer counts (2 paths, 4 modes), but
no QueryDisplayConfig entry, rejection, or serialization is sampled,
including after the new entry/rejection diagnostic. No sampled source
allocation, bind, flip, or external present occurs. Both trials end
with 0xC0000374 before Start; the original single-output boot still works.
This narrows the issue to the early guest graphics initialization path;
it does not prove that the absent DockingController is responsible.

The next diagnostic labels only allowlisted graphics modules from the
existing stack classifier at the display-info and buffer-count calls,
and at a genuine compositor heap-failure exception or termination.
It must not change exception dispatch, display flags, or guest data.

### Lab66 caller classification (Jan 1)

The persistent Lab66 signed update retains the existing Windows image,
boots normally before and after the external trial, and again exits the
external boot before a frame. Actual display-info requests -2 and -11
originate in DXGI (the latter also includes DWMCore in the recognized
stack). Buffer-count requests originate in DWMCore; both native monitor
callbacks succeed, and no QueryDisplayConfig call or source-1 present is
sampled. DWM's real terminate syscall reports 0xC0000374, with no known
graphics caller captured at that late stage. This is not a Continuum
success. A dock-style attachment after normal initialization is worth
investigating separately from the failing boot-time topology.

### Automatic native Fold layout switch (restart-based candidate)

The settings switch is off by default. It applies only after a genuine
native Fold panel boot, when the foreground screen has focus, is not
in multi-window or picture-in-picture, and its exact full window size
is the other supported Fold panel. A 1.2 second stable candidate on the
same guest link revalidates the currently drawn frame and normal restart
eligibility. Transient or unknown sizes, stock recovery, live/scale or
external experiments, focus loss and closing cancel the pending switch.
It uses the existing normal shutdown acknowledgement and reboots once;
this is not yet a live Windows resize, nor is Continuum proven. The
ordinary controls remain available. Host fixture checks include fold
bounce, stale link, backgrounding, unsupported geometry and the two
supported panels; isolated physical viewport transitions still need
verification. Save work before enabling automatic restarts.

### Lab67 measured automatic fold cycle (Jan 1)

Signed persistent Lab67 installed in place. Stock Start stayed at the
original resolution after enabling the new preference. From an explicit
native 1968x2184 boot, changing only the isolated Android window size to
1080x2520 initiated ordinary Windows shutdown (observed by eight seconds)
and genuine native cover Start (observed at 123 seconds). A reverse size
change produced ordinary shutdown and the full 1968x2184 Start again.
Both reports recorded parent and drawn sizes equal to the respective
panel, two source-0 allocations and binds, eight sampled actual flips,
and the original native densities (300% cover, 250% inner). The existing
Windows drive was retained; seven genuine Quick Actions were visible
after automatic unfolding. The preference was restored to off and normal
1440x2560 stock recovery was verified, followed by orderly shutdown.
These are emulator-simulated viewport changes, not physical Fold testing
or seamless live reflow.

### Deferred external attachment candidate

The armed external session prepares its independent framebuffer and
monitor/input state but initially publishes only the phone monitor even
when all the backing facilities are installed. The user first sees real
stock Start, then requests Attach external display once in Lab Settings.
The host admits that request only from the negotiated local external
renderer, after a real registered 15254 compositor primary frame, while
the session is ready and not shutting down. On attachment it publishes
the actual backed monitor topology, notifies existing PnP subscribers of
the already-enumerable virtual monitor and touch interfaces, and wakes
local terminal queues with one Arrived event per new device. The guest
still decides terminal assignment. Neither the old empty mode state
notification nor an invented projection success is used. Report samples
extattach and extarrival distinguish admission, enqueue and guest fetch.
This candidate needs an isolated boot, attachment, and actual verified
external present and native shell before claiming Continuum works.

### Lab68 measured deferred attachment (Jan 1)

Signed Lab68 normal stock Start and retained v0.7.6 verified. The armed
external session also reaches genuine stock Start; the explicit Attach
external display once request succeeds (extattach 0 127 2 1). The actual
DWM terminal queue enqueues and fetches Arrived for both the monitor and
input device. DisplayManager calls the real QueryDisplayConfig with two
paths and four modes, which succeeds repeatedly, and both source names
are queried. Native monitor callbacks enumerate the two distinct panels.
Unlike boot-time attachment, no compositor termination was observed.
However no source-1 present was recorded, and the primary picture stayed
unchanged despite a normal swipe. Windows shut down through the existing
control and recovered to ordinary stock Start; the second shell is not
working yet.

The follow-up sends the normal top-level WM_DISPLAYCHANGE notification
for the actual monitor addition (Microsoft's display-aware application
contract), without changing the existing phone mode or forcing windows
to move. It also samples actual terminal creation/assignment/switching,
post-attachment compositor allocation/bind/present and returned statuses
with independent budgets from the startup samples. The separate PnP and
TTM arrival paths remain intact. No unsupported display configuration
request or ownership permission is faked.

### Lab69 and Lab70 measured terminal assignment (Jan 1)

Signed Lab69 and Lab70 stock and deferred Start sessions reached the
original Windows shell with the existing guest image retained. In both
trials the monitor was attached only after Start was visible. Lab69 used
1968 x 2184; Lab70 used a 1280 x 720 landscape reference mode, consistent
with the documented wired dock minimum. The existing native Fold modes
were not changed. Before the Lab70 attachment, a left swipe opened the
genuine app list and the reverse swipe returned to Start. The same
gesture after attachment did not change the displayed frame.

In both runs the actual terminal manager consumed Arrived for the
monitor and input and assigned both to terminal zero (extterminal
1 3 0 1 and 1 4 0 2). No separate terminal creation/switch was observed.
DisplayManager queried two paths and both source names, but its sampled
target queries concerned the phone target. The native phone frame
remained unchanged at 8 and 75 seconds and after the matching swipe.
Lab70's independently bounded early-present and mode-entry diagnostics
recorded no new DWM samples or external present after attachment. This
rules out the Fold aspect ratio as the sole cause; it does not prove a
particular shell component is responsible. Both experiments shut down
normally and recovered to stock Start.

The stock image exposes Connect in its expanded Action Center and a
wireless display link in Display settings. Neither opened a visible
projection panel in the isolated stock observation. No external
device was selected, nor were system settings changed.

### Lab71 proposed app-scoped projection observation

Calculator+ 1.0.16 has an opt-in two-minute availability check using
the public Windows.UI.ViewManagement.ProjectionManager property.
It keeps only a short sample number, pending/completed result and
whether availability ever became true in its own local state so a
later ordinary restart can expose the last sample even if the display
stalls. It does not create, assign, or force terminals, change display
mode, or request projection of a view. Normal Calculator+ behavior
and saved values are unchanged. Compare the property before and after
a single real dock attachment; absence of a sample or a pending result
is not itself proof the property returned false.

Reference: https://learn.microsoft.com/en-us/uwp/api/windows.ui.viewmanagement.projectionmanager

### Lab71 measured app projection availability (Jan 1)

Signed Lab71 stock boot and Calculator+ 1.0.16 were verified, with
prior result 77 retained. In the deferred 720p session the app's
public projection-display property returned false. The numeric sample
counter advanced from 4 to 12 across an Android Lab Settings open/back
control without attachment. The single subsequent dock attachment
froze the actual Calculator+ picture, including after a menu tap, with
no second frame. The actual TTM assignment and DisplayManager queries
repeated the Lab70 trace; there were no post-attachment compositor
present or mode-entry samples. Normal shutdown and stock recovery
succeeded. Reopening Calculator+ without rearming the check displayed
"P 59: no (seen no)" and preserved 77. The app dispatcher and ordinary
public availability calls therefore continued despite the frozen
compositor; projection availability never became true in the sampled
window. That is not evidence that the whole OS had stopped, nor that
a separate desktop session ever existed.

### Lab72 proposed monitor-only control

Keep the same 1280 x 720 display, backing and ordinary notification
contract, but omit the optional external virtual touch device from
HID enumeration, terminal inventory and arrival, raw input
registration, and host notification/injection. The actual internal
phone touch path and existing keyboard input are unchanged. The
original Microsoft Continuum design originally did not support
external pen or touch; this is a bounded compatibility control, not
a decision to remove touch from the eventual Fold experience.
Observe whether Windows starts a separate terminal and renders real
frames; retain recovery and avoid forced assignment.

Reference: https://learn.microsoft.com/en-us/windows-hardware/design/device-experiences/continuum-phone

### Lab72 measured monitor-only deployment (Jan 1)

Signed Lab72 stock Start and phone touch/app list worked. Before the
deferred monitor-only control, Calculator+ advanced from P4:no to
P12:no through the matched no-attach Settings/menu interaction. The
single dock attachment published only monitor 3: its actual Arrived
event and assignment to terminal 0 were recorded, with no external
touch arrival or assignment. Both display paths were queried again.
The phone picture was unchanged at 8 and 100 seconds and after the
menu tap; no post-attachment compositor present or mode entry and
no external frame were observed. Normal recovery succeeded, and the
app's persisted result again read P59:no (seen no) and retained 77.
External touch is therefore not the sole cause. The authorized image's
missing DockingController remains a plausible blocker, not proof of
the sole cause. Avoid further geometry/input variations absent new
evidence of a projection activation contract.

### Lab73 proposed native automatic cold start

The existing automatic Fold layout preference now also chooses the
known full-window native Fold panel at an ordinary cold launch with
the configured image and display sampling enabled. Only the exact
1968 x 2184 and 1080 x 2520 panels qualify; unknown or multi-window
geometry falls back to stock. No automatic external display trial is
started. The off-from-Settings stay-off condition and explicit
Settings Start/Retry stock recovery are retained. The existing
foreground-only debounce and orderly restart for later fold changes
remain unchanged. Verify opt-in cold boots at both full Fold sizes,
preservation of the prior Calculator+ state, and an explicit stock
start with the preference still on. This is native boot-time layout
selection rather than seamless live resizing.

### Lab73 measured native cold start (Jan 1)

Ordinary cold launch with the preference enabled selected the full native
1968 x 2184 and 1080 x 2520 panels in the isolated ARM64 emulator. Both
reported matching parent, content, child, proposed and drawn dimensions and
matching guest shell mode, with two native allocations and bindings and
eight flips. The automatic inner-to-cover restart produced real Start and
system bars. Explicit Settings Start with the preference still on retained
stock recovery. The original guest was shut down normally, with the
preference off. This does not establish seamless live reflow.

### Full image account-generation consistency

A complete matching 15254 ARM64 source set plans three original Docking
packages in the full profile. The separate bare build and its unmodified
verification succeeded. Normal isolated account generation completed, but
the final assembler correctly refused a policy mismatch. The guest kernel
unconditionally overrode the image's blank-password restriction at registry
setup, so the generated account metadata did not match the manifest policy.
Preserve the original image policy only for the documented image-provisioning
command, retaining normal app behavior and all existing assembler checks.
Re-run account generation on a fresh isolated drive and
verify the full pack; then test normal boot and the independent external
monitor. No original Windows packages or generated account data are tracked.

### Full image import (Jan 1)

The full profile build and verification passed after the scoped provisioning
change. The resulting pack verified 8,999 files. Lab74's original stock
image still booted normally, and importing the full pack on the isolated
clone failed before guest startup in package reconstruction (missing store
56). An offline update of a copy of the stock image reproduced the same
error. A synthetic package containing empty stored and deflated members in
a block with nonempty plain data reproduced a missing store file. Empty
package objects have no backing bytes, so their read must not open an absent
store; the decoded-block checks and full package size/CRC checks remain
unchanged. The regression failed before this change and passes afterward,
including a fresh unpack and interrupted update. The previous full-pack
update resumed successfully (1,361 changed files); its case-sensitive
verifier reported 47 pre-existing speech paths under TTS vs tts. Each
case-only match had identical SHA-256, with no missing or differing bytes.
An independent fresh full unpack completed in 39.9 seconds on the Surface
with two threads and all 8,999 files verified using the unchanged verifier.

### Full-image clean-install dock control (Jan 1)

Lab75 boots the verified full image both as an in-place upgrade and as an
independent clean installation. The latter completed normal first-time
setup and inbox app installation without a personal account. A 3 GiB Android
VM ran out of memory while loading the app list after setup; increasing the
isolated VM to 4 GiB within the host guard allowed normal boot, app enumeration
and the matched one-time monitor-only trial. The native app list has no
visible Continuum entry in the C section; that does not establish whether
its hidden host is registered or activated.

Before attachment, the normal Calculator Plus projection check reported no.
Windows acknowledged the independent 1280 x 720 display arrival, associated
it with terminal 0, and enumerated two paths and four modes. The last visible
projection sample was P19:no. The 8-second and 100-second phone captures
and a subsequent ordinary menu input were byte-identical. There was no new
terminal creation/switch, external graphics allocation, independent present
or desktop frame. Explicit stock boot recovered the original Start screen.
The original and upgraded test images remain unchanged. The clean-install
control rules out merely skipped first-time setup as a sufficient explanation;
it does not prove which native docking package or activation interface is absent.

The next diagnostic build observes only allowlisted docking component names
as numeric candidates: 1 DockingControllerHost.exe, 2 DockingController.exe,
3 DockingController.dll, 4 MobileProjectionManager.dll, 5 Docking.VirtualInput.dll.
dockmodule records module ID, stage (1 actual file-open result, 2 actual
local image-map result), and the unchanged status. dockspawn records
executable candidate ID, stage (1 image-open result, 2 successful process
creation), status and child host PID (zero before a child exists). A basename
match is not authenticity or activation proof. Parent and child PIDs permit
correlation with ordinary numeric display events. No raw file paths, arguments,
registry data, policy changes, registration forcing or access-check changes.
The host classifier and Java bounded report validation tests passed locally.

### Lab76 full-image native layout and docking trace (Jan 1)

The full-image guest boots the 1968 x 2184 native panel at 250 percent; the
host content, child and drawn guest dimensions all match. Its original
Start pins still occupy the left half of the 12-small-column grid. Native
Action Center displays 7 collapsed and 14 expanded actions. Rotation lock
changed state and returned to its original state on a second tap; All
settings at the right edge opened the real Windows Settings app. The empty
notification list rendered normally; delivery of a new notification was not
measured. The automatic Fold-layout preference is enabled on this guest.

In the separate stock-size monitor experiment the pre-attach numeric report
had only docking module 4 open/map success in the Calculator process. The
post-attach report added the normal DWM and Calculator callbacks but no
other docking-module or process-creation sample. The external monitor was
assigned terminal 0, projection availability remained false (P38), and the
8-second, 100-second and after-input captures were identical. A bounded
basename sample cannot establish package registration or exclude every
activation path. The fresh image's normal Apps and features list does not
show Continuum, but the original package's provisioning declares
UninstallDisabled, so absence from that list is not proof of registration
failure.

The original full-image APPX is an ARM32 Windows.Universal application with
its own docking entry point and the ms-secondary-screen-controller URI
association. Its MPAP_Docking_001.provxml is present, references the package
and its existing license, and contains no reason to infer that Windows
registered it. Its public signing certificate metadata has the Microsoft
Development PCA 2014 chain, also present in DevicesFlow, MiracastView and
MicrosoftEdge. The original Camera and Calculator bundles use Microsoft
Marketplace/retail chains. Upstream documents trust failures for the former
packages; this is a strong registration hypothesis, not a measured error code
for DockingControllerHost. Keep upstream integrity behavior unchanged.

Calculator+ 1.0.17 adds a user-invoked, app-scoped Windows Launcher
QueryUriSupportAsync call for the fixed, declared URI. The app records the
actual available/not installed/unavailable/not supported/unknown status or
API error; it never launches, installs, re-registers or changes an app or
policy. A successful query means the ordinary Launcher reports a handler,
not that the independent screen or the named executable actually starts.

### Lab 77: distinguish a protocol result from package registration

The full-image update completed with two changed files, but Lab 76's older APK overlay restored its Calculator+ 1.0.16 files at boot. Its normal overlay sync reported two updates. A matching Lab 77 APK from the next source commit restored the intended 1.0.17 overlay without another image import; native unfolded Start and Calculator+ worked. The ordinary two-argument Launcher query returned `NotSupported` (3) for the Continuum scheme. This is not a package-deployment or signature result.

The following Calculator+ 1.0.18 probe adds the documented exact-package-family overload for the same fixed URI and a separate `ms-settings:` control. Both use the normal read-only Launcher API; neither launches, registers, modifies trust, or changes the guest policy. The package family is derived from the original manifest name and publisher metadata. A negative query alone is not a proof of certificate rejection. The native ARM64 app build passed; guest execution of these two additional queries remains to be verified.

### Lab 78: exact package availability and source audit

The matching APK with Calculator+ 1.0.18 installed in place. The native unfolded Start and Calculator+ worked without a new image import. Fresh results from the same ordinary Launcher API were: generic Continuum URI `NotSupported` (3), exact original package `AppNotInstalled` (1), and the Settings URI control `Available` (0). This establishes that the original host is not available as an installed application for this user, not why its deployment failed.

The complete supplied selfhost archive contains the separate ARM32 DockingControllerHost.appx and its original provisioning license, plus the native Windows.DockingController manifest, DLL and assets. The native manifest names DockingController.exe as the application executable; no file by that name exists in the extracted cabinet set. The localized .exe.mui is not an executable. The native package may be a leftover artifact; its role in the later ARM32 host flow has not been established. A compatible OEM retail source or actual deployment record is needed before diagnosing a signature failure or changing the guest. The current test instance was shut down normally and preserved. No trust or registration policy was changed.

### Lab 79: inspect the stopped guest's exact docking deployment rows

Further source audit: the supplied DockingController.dll is ARM32 and exports StartApplication as well as standard WinRT factory functions. The original loose package blockmap lists only AppxManifest.xml, so its reference to an absent DockingController.exe may be a legacy artifact rather than evidence of a required missing executable. A standard Windows host Authenticode check of the original separate ARM32 host reports an untrusted root for the Microsoft Development PCA 2014 chain. That is a host verification observation, not the mobile guest's unmeasured installation error.

The local docking package report is a stopped-guest, opt-in diagnostic. It copies at most 64 MiB of the existing StateRepository database and sidecars into private temporary cache, opens only that copy read-only, and shows the fixed original Continuum host, native DockingController, and Settings package rows using the exact publisher suffixes as controls. It exports no database, account IDs, arbitrary rows, or exception messages, and makes no registration or trust changes. It distinguishes missing, staged, and per-user deployment state; it cannot report a historical installation HRESULT. The actual SQL filter passed a synthetic SQLite test with missing, staged, native and installed control rows and exclusion of unrelated and wrong-publisher rows. Android Java compilation passed; on-device integration remains unverified.

Lab 79 actual result: the signed upgrade installed in place on the preserved guest. The standard launcher Settings shortcut opened without booting Windows, and the report read the stopped instance. The result was no package row for either Continuum host or native docking; Settings control `2a4e62d8-8809-4787-89f8-69d0f01654fb_10.0.15254.0_neutral_neutral_cw5n1h2txyewy` had type 1, signature 3, deployment 2, status 0, and one application. The original host's absence is not just a missing user activation or a launcher ambiguity. The normal host signature control (the source image's original Calculator stub bundle) verified successfully, unlike the supplied development-signed Continuum host. No registration change or Windows restart was needed for this audit. A matching production-signed ARM32 host from an authorized retail source would be a useful comparison; a 32-bit retail recovery image is not a replacement for the existing ARM64 guest.
### Retail Lumia 950 comparison and normal deployment trial

A user-supplied stock Lumia 950 15254.490 MainOS partition contains a production-signed ARM32 DockingControllerHost.appx. Only relevant system files were read; no Data partition or user data was accessed. The WOF-compressed stream was decoded locally, the complete APPX archive CRCs passed, and Windows Authenticode verified the Microsoft Marketplace CA G013 signature. Its manifest identity, version 1.0.11111.0, architecture and declared protocol match the selfhost package. Both archives have 77 entries, 72 identical; the blockmap, code integrity catalog, signature, Docking.winmd and host executable differ. The shipped license matches the original supplied image byte-for-byte; no donor license was imported. The declared ARM VCLibs dependency is version 14.0.0.0 or newer; the selfhost source includes ARM VCLibs 14.0.24123.0, but guest registration is not yet proven. The retail image also lacks the loose DockingController.exe.

A separate disposable copy of the known-good Surface VM was used. The existing normal package importer displayed the exact identity, architecture and verified digest, then copied the APPX to Windows Downloads. The genuine Windows File Explorer install prompt recognized Continuum from Microsoft Corporation. After the ordinary install confirmation, Explorer returned without showing an error. The original Start and Calculator+ worked. The fresh generic/exact/Settings URI results remained 3/1/0, and after normal shutdown the stopped-guest report still showed no host or native docking rows while Settings remained installed. The historical deployment HRESULT is not known. No trust, policy, permissions, native OS files, or original guest were changed. Android and Windows were shut down normally.

The next read-only report adds the exact Microsoft.VCLibs.140.00 framework identity, keeping the fixed publisher suffix and numeric output limits. Presence of an ARM package in source does not establish that the dependency was installed for the active guest user. This report does not install or register any package.
Lab 80's authenticated signed upgrade installed in-place in the disposable retail test guest while Windows was off. The actual report showed Microsoft.VCLibs.140.00_14.0.24123.0_arm__8wekyb3d8bbwe, type 2, signature 2, deployment 2, status 0, apps 0. The dependency is registered, not merely available in source. Neither docking package had a row; the Settings control remained registered with one application. The same ARM framework APPX from the retail MainOS had a valid Microsoft Marketplace CA G015 signature and was byte-identical to the source framework APPX. The exact framework filter's synthetic SQL fixture and Android Java compile passed. No framework package was installed, no Windows boot was required, and no policy was changed. A missing VCLibs framework is ruled out; the original host deployment error code is still unmeasured.
### Passive deployment evidence

The supplied full source and extracted cabinet set do not contain the normal wevtapi.dll or wevtsvc.dll; a downlevel legacy API shim does exist. Microsoft's documented cross-publisher AddPackageAsync requires packageManagement, which the authored calculator does not declare. No new capability or privileged installer is added. Instead the stopped-guest report checks metadata for only the two exact AppX deployment and packaging event channels, and scans bounded complete lines of the current and previous app-owned kernel logs for the fixed host package name or identity and explicitly labeled numeric HRESULT tokens. It emits only counts and numeric codes, not raw records, error messages, paths or account data. A code is a candidate log observation, not a measured deployment HRESULT until its provenance is established. The synthetic fixed-channel and package-code filtering test passed locally; on-device evidence is pending.
Lab 81 actual result: the signed upgrade installed in place on the disposable retail test guest while Windows was off. The package report again showed the host and native docking absent, the Settings control present, and ARM VCLibs registered. Neither of the two exact AppX Operational event files was found; bounded current and previous kernel log scans each reported zero package-name lines and no labeled codes. The failed Explorer operation's native HRESULT is not recoverable from these diagnostics. This does not establish a specific trust, capability or licensing failure. Since no permitted ordinary app-level diagnostic path was verified, further uninstrumented deployment or monitor tests are paused, with both test and known-good guests preserved. Genuine Continuum remains unverified.

### Lab 81: original OEM deployment succeeds on a clean guest

The supplied OEM retail package was compared with the authorized full selfhost source. Both original provisioning descriptors (`MPAP_Docking_001.provxml` and `mxipupdate_Docking_001.provxml`) are byte-identical across the two sources, including their existing package and license references; the license is also identical. The Windows Mobile preinstallation documentation distinguishes this original first-boot process from the user-installed APPX flow. No change was made to either descriptor, license, certificate, signature, capability, or deployment policy.

A separate private candidate contained only the intact production-signed retail APPX and the two current project-owned Calculator+ 1.0.18 files in place of their older versions. The original full-image verifier passed, and the normal W10P packer verified all 8,999 files. A separate disposable emulator was reset and imported using the normal app UI. Setup was completed by the operator without a Microsoft account, and the genuine Apps screen reported that all apps had finished installing. The ordinary native Start screen appeared, and the alphabetic list showed both Continuum and Feedback Hub.

Measured results: Calculator+ reported generic Continuum URI Available (0), exact original package Available (0), Settings control Available (0). The original Microsoft Continuum app opened to its welcome wizard and then the wired-dock connection screen. On graceful shutdown the existing scoped package report showed 42EB8343-F0BF-4208-BCC6-52F5E308E81B_1.0.11111.0_arm__8wekyb3d8bbwe: type 1, signature 2, deployment 2, status 0, apps 1. The native Windows.DockingController row remained absent; VCLibs and Settings were registered. No original deployment HRESULT was recovered, so the precise reason for the earlier failure remains unknown. The combination of the intact retail-signed package and ordinary OEM provisioning resolved registration without changing trust or licensing checks. Genuine independent display rendering, projection availability, and input are not yet verified. Preserve this installed test guest separately before another one-shot monitor experiment.

### Registered Continuum: one-shot reference monitor

The successfully provisioned guest was shut down and copied to a new disposable emulator. The existing display experiment first booted the internal 1440 × 2560 output, and the original Continuum wizard opened to the wired-dock screen. One 1280 × 720 reference monitor attachment was requested. The bounded report recorded successful docking-host process launch, original docking-module samples, two display paths and four modes queried by the host, and monitor arrival. The shell's own terminal assignment remained monitor 3 → terminal 0 (`extterminal 1 3 0 1`). There was no second scanout allocation, bind, flip, or external-view switch. Three captures (including after a Start-button input) were byte-identical; the original wizard remained at its wired-dock prompt. The guest shut down normally. The separate registered baseline remains unchanged.

This separates original-app deployment from virtual display/terminal integration. The terminal manager deliberately leaves assignment to Windows. The existing virtual monitor has a PnP interface listing but does not necessarily have matching devnode/property backing. To measure whether Windows asks for that backing, an opt-in, bounded `extpnp` diagnostic reports only fixed monitor class or exact synthetic monitor identifiers, numeric operation category, list count or existence/success, and device/interface category. It never outputs arbitrary device names, registry keys, property content, access flags, or other user data, and changes no replies, policies or assignments. Operation 1 is the monitor interface listing, 9 is the monitor device listing, 2–6 are ordinary fixed-name validation/status/property-related queries (record existence, not their final property status), 7 is alias source-property existence and 8 is interface-key open result. Target 0 is the fixed class list, 1 internal, 2 external. The report's field bounds and malformed/private suffix exclusions passed the existing standalone Java regression suite. Native compilation and on-device evidence remain to be verified. Do not infer the monitor metadata is the cause unless the new trace demonstrates relevant calls.


### Lab 82: registered host monitor trace and ABI comparison

The signed in-place Lab 82 test repeated one ordinary wired-dock attachment on the separate registered clone. Windows again supplied two active path records and four modes; the original host requested source names for indices 0 and 1, but preferred mode, target name and base technology queries in this sample were for index 0 only. The shell's own monitor enumeration callbacks continued over both monitors. The original host sometimes stopped after its primary callback and once completed both. The shell again assigned monitor 3 to terminal 0; there was no source-1 allocation, bind, flip, or independent frame. Three captures including a Start input were identical. The scoped report contained zero matching extpnp events; this does not establish a missing devnode/property as the cause. The guest and Android emulator were shut down normally; the registered baseline is untouched.

A separate Windows ARM64 host ABI test decoded the actual serialized 72-byte DISPLAYCONFIG_PATH_INFO and 64-byte DISPLAYCONFIG_MODE_INFO packets using the installed Windows-compatible SDK header types. All assertions passed for the internal 1440 x 2560 output plus three external geometries (1280 x 720, 1968 x 2184, 1080 x 2520). Source and target IDs, mode array indices, flags, connector technology, refresh, geometry, origin and pixel format agreed with the declared types. This validates the packet layout, not Windows Mobile's interpretation or independent display scanout. The test can be built with a Windows C++20 compiler from kernel/tests/display_topology_windows.cpp.

The next read-only trace measures ordinary display identity lookups rather than changing the terminal decision. The opt-in dual-output event extidentity records four bounded numeric fields: API kind (1 adapter enumeration, 2 monitor enumeration, 3 display settings, 4 monitor-to-device-name, 5 monitor DPI), requested source class (0 internal, 1 external, 2 other/invalid or out-of-range), actual selected source (0, 1 or 2 for no result), and success bit. Existing successful or failed operation behavior remains unchanged. It contains no arbitrary device names, handles, output buffer contents or account data. The Java report tests include valid fixed examples, mismatched source or status combinations and malformed/private suffix exclusions. Do not treat a zero count as evidence that the underlying API is unused outside the observed trace.


### Lab 83: monitor-name mismatch and targeted correction

Lab 83 installed in place, reached the original wired-dock screen and attached the reference monitor once. The repeated three captures were identical; there was no independent allocation, bind, flip, or external view. The scoped report contained 470 lines. For both the shell and the original docking host, internal DPI lookup (extidentity 5 0 0 1) and external DPI lookup (5 1 1 1) succeeded; both were followed by monitor enumeration with the primary GDI name (2 0 0 1). The docking host independently enumerated both adapters and queried both source settings successfully. Monitor-name queries via the previously traced GetHDevName path were absent. This is stronger evidence than treating target enumeration as a successful desktop.

The original, locally authorized Windows Mobile ARM64 and ARM32 standard GetMonitorInfoW implementations were inspected solely for display API interoperability. Both request the monitor name for the specific input handle; the native implementation uses the existing NtUserCallTwoParam display-name routine 3, with the result at MONITORINFOEXW's 32-WCHAR device name field. The emulator's existing routine unconditionally returned the primary name for every monitor, explaining the name mismatch observed after external DPI lookup. The fix resolves the actual monitor handle through the emulator's existing monitor_source mapping and produces its corresponding fixed, NUL-padded GDI device name. Invalid monitor handles or missing/nonwritable output buffers fail normally. The existing GetHDevName path uses the same fixed name selection while retaining its previous write extent. No other multiplexed routine, guest binary, policy, trust, permissions, or terminal assignment is changed. The new event kind 6 records only the ordinary name request's source class and result. This correction is necessary for consistent monitor identity but has not yet been shown to restore the Continuum desktop.


### Lab 84: independent terminal and real projection availability

The persistent-signed monitor-name correction passed both normal CI checks and installed in place on the isolated registered Surface guest. The internal stock Start screen and original Continuum wizard remained usable. After one normal 1280 x 720 wired reference attachment, the shell and original host both correctly resolved the external monitor's name (extidentity 6 1 1 1) and then queried that monitor (extidentity 2 1 1 1). Windows itself created terminal 1, set its state, and reassigned monitor 3 to terminal 1 (extterminal 1 3 1 1). The old frozen wired-dock screen advanced to the original welcome-screen question, and the phone could open Start and apps normally. The real shell showed its native external-display control banner. The existing Calculator+ read-only ProjectionManager probe showed P 6: yes (seen yes). No confirmation of a visible welcome screen was given because no independent frame or external-view switch was available. The final bounded report lacked externalpresent; the primary source retained successful presents, and later display output queries included both modes. A lack of source-1 samples in the old allocation/present events is not definitive because their quotas are shared with source 0. The guest and Android emulator were shut down normally. The separately preserved registered baseline is untouched.

The next trace reserves independent bounded source-1 samples. Event extscan includes only operation categories and fixed numeric classifications: 1 = explicit source-1 or external-sized allocation (source class 0/1/2 other, size-match bit, stage 0 request / 1 individual allocation prepared / 2 allocation failure; a size match alone does not establish source identity, and a later batch failure can roll back a prepared allocation); 2 = explicit source-1 mode bind entry (source 1, memory-present bit, zero); 3 = source-1-related present request/allocated-source classifications (0/1/2 other or unknown, stage 1 token / 2 invalid allocation/context / 3 source mismatch / 4 pre-wait / 5 post-wait / 6 general entry); 4 = actual external flip result (source pair 1/1 and return status); 5 = source-1 owner request result (count, seen-source mask, status); 6 = external mode bind result (source 1, early-reject bit, status). No arbitrary flags, buffers, handles, memory addresses, device names, guest contents, ownership checks, permission changes, or behavior modifications. The original extgfx and initial primary samples remain unchanged. externalpresent is still the separate proof of a copied frame; the host transport and Android viewer should be investigated only if that event appears. The filter rejects out-of-range and inconsistent fields and nonnumeric/private suffixes.


### Lab 85: no observed secondary graphics requests despite logical dock

The signed independent scanout trace succeeded in place and preserved the Lab 84 behavior. The original wizard advanced to its welcome-screen question, the real external-display banner remained on the responsive phone Start screen, and the shell created and assigned monitor 3 to terminal 1. Both the shell and the original host queried source and target metadata for indices 0 and 1, including the corrected names, preferred mode and target base technology. Two scoped reports (502 and 579 lines, before and after normal phone Start interaction) contained zero extscan and zero externalpresent events. The independent quotas prevent normal primary frames from preempting these targeted categories; this is evidence that the measured paths did not observe a source-1 or matching-sized allocation, relevant bind/present or completed external copy. It does not assert that every possible graphics path in Windows was traced. The reference external view switch was absent. The guest was shut down normally. Repeating the same wizard-only attachment would add little evidence.

The authored Calculator+ adds a separate opt-in test using the documented CoreApplication secondary-view and ProjectionManager APIs. The original registered package identity, version 1.0.18, manifest, resources and capabilities remain unchanged in this private in-place test. It creates a new app-owned view, schedules the fixed test card and activation on that view's own dispatcher, obtains its ApplicationView ID, and requests projection from the active anchor view using StartProjectingAsync. It records only the operation's status in its own local state; StopProjectingAsync and a 90-second bounded timer allow cleanup, and the secondary window is closed through its own dispatcher. No fake welcome screen, guest policy changes or terminal assignment are involved. A successful app projection or an actual test-card frame is not proof of the original Continuum desktop; the purpose is to test the external framebuffer separately from the shell wizard. The authored ARM64 app build passed against the existing authorized metadata and the new overlay executable hash is recorded; actual on-device projection remains to be tested.


### Lab 86: projection API success without secondary rendering

The persistently signed Lab 86 installed in place on the existing isolated guest. The
original wired Continuum wizard advanced to the welcome-screen question, terminal 1
was independently assigned, and the native phone banner appeared. Calculator+
reported projection available and the new normal app-view request displayed
"Projection API succeeded (test view)." The phone still showed Calculator and
no test card or external-view selector appeared. Both bounded reports (657 and 655
lines) had zero extscan and zero externalpresent events. The documented API can
report success when it falls back to the primary display, so success alone does
not establish an externally rendered view. Stop was requested once but the on-screen
status did not update before normal Windows shutdown. The isolated emulator was
powered off and the original guest remains untouched.

The next diagnostic observes raw screen dimensions and ApplicationView.VisibleBounds
for the anchor and app-owned secondary view using standard WinRT APIs on their
respective dispatchers. It records only bounded dimensions or unavailable status in
the app's own UI and store, immediately after successful projection and again after
a short delay when the ordinary timer/dispatcher is responsive. This helps distinguish
a primary fallback from a secondary view that lacks scanout. It changes no registration,
capability, monitor assignment or security policy. The manifest and resources are
byte-identical to the registered overlay.


### Lab 87: distinguish view shape from raw display metrics

The signed in-place trial reached the genuine Continuum welcome-screen question and
native banner. The app-owned projection API returned success. The two view-local
geometry samples remained: anchor 1440 x 2560 raw px, 360 x 568 visible DIP;
projected view 1440 x 2560 raw px, 320 x 180 visible DIP. Thus the secondary
window had the landscape aspect ratio of the 1280 x 720 reference target, but
DisplayInformation reported the primary raw geometry. The apparent 4x ratio is
not itself a measured RawPixelsPerViewPixel value. The report contained 657 lines,
zero extscan, zero externalpresent; no external view selector or card was rendered.
Normal shutdown and Android power-off passed. The preserved guest is unchanged.

Read-only analysis of the locally authorized Windows.Graphics.dll confirms it imports
MonitorFromWindow, GetMonitorInfoW, GetSystemMetrics, GetDisplayConfigBufferSizes
and GetDpiForMonitor. The ARM64 MinUser's ordinary MonitorFromWindow routine
obtains the real window rectangle and calls its shared monitor selection routine.
This does not prove which call led to the observed raw metrics mismatch.

A concrete emulator bug is that NtUserGetDpiForMonitor always used the phone
panel's metrics even for the external HMONITOR. The correction selects the backed
external panel's existing 144 DPI / 150% model for the actual valid second monitor,
preserving the single-output path and ordinary awareness conversion. Invalid
monitor handles fail in the dual-output path. The fixed numeric extdpi event
records only source class, requested DPI type and actual returned DPI values,
with independent per-output budgets and no handles, names, contents or access
changes. The host fixture verifies original 384 effective DPI at 400%, external
144 effective DPI at 150%, and both unaware conversions to 96. Calculator+ now
also reports the documented view-local RawPixelsPerViewPixel result, independently
of observed bounds. A successful correction must be assessed against actual
projection and committed secondary frames, not inferred from the host fixture.


### Lab 88: actual per-view scale and wrong monitor selection

The signed in-place trial reached genuine dock setup and the original
welcome-screen question. The normal app-view projection returned success.
The displayed metrics for the anchor were 1440 x 2560 raw, 360 x 568 DIP
at 400%; the projected view remained 1440 x 2560 raw, 320 x 180 DIP at 400%.
The scoped 657-line report had zero extdpi, extscan and externalpresent.
Thus the corrected NtUserGetDpiForMonitor endpoint was not observed on this
path. The shell and original docking host selected external monitor identity
and NtGdiGetCurrentDpiInfo correctly. The Calculator+ process enumerated
both adapters and queried both outputs, but all its observed monitor DPI and
name requests selected source 0, including after its normal projection module
load. This isolates an upstream identity/placement discrepancy, not an
incorrect DPI response from the existing source-aware endpoint. No independent
frame or external selector appeared. Normal guest and Android shutdown passed.

The next diagnostic observes fixed named display DC request classes, actual
device-cap geometry and HDC-to-adapter result without altering any of them.
extdc records operation 1 (open, request class, success, zero), 2 (cap, class,
index 8/10/117/118, returned dimension), 3 (adapter open, class, returned
source 0, success). Classes 0/1 are exact primary/external GDI names, 2 the
default desktop, 3 unknown. The name comparison reads only the fixed expected
length from a validated caller string; no arbitrary names, pointers or contents
are retained. Default DC metrics correctly stay primary; no named DC behavior
is changed without evidence it is used. extviewmetric records the existing
monitor DPI or monitor-name operation, a bounded per-process diagnostic thread
ordinal, actual monitor class and returned scale/status. The app also measures
its two normal XAML Window.Bounds rectangles on their own dispatchers. Ordinary
XAML bounds are not proof of global physical monitor placement. No policy,
registration, permissions, native OS binary, or monitor assignment is modified.
The fixed-event filter regression suite and the authored ARM64 app build passed.
