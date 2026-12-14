# iOS 18.7.9 (22H355) on iDroid, as an iPhone XS and XS Max

The bring-up's report, by phase of the plan. Everything below was measured on GitHub's arm64 Linux
runners (`.github/workflows/ios18.yml`) unless it says otherwise. **iOS has not been booted on an
Android device yet**, and no one has looked at its picture: what the panel shows is known from
`tesseract`'s words and a count of lit pixels, as a picture of the firmware is not kept.

## Summary

iOS 18.7.9 installs and boots to its **Home Screen** on the arm64 runner for both phones, drawn by
the CPU and by Metal on a software GPU, and answers touches. **No app has been seen to open on it:**
a tap on Settings, the one app tried, brings an alert that the app "Needs to Be Updated".

| | iPhone XS | XS Max | iPhone14,7 (iOS 27.2.1, to compare) |
| --- | --- | --- | --- |
| Install, `run.sh` | passes | passes | passes |
| Boot, CPU | Home Screen | Home Screen | Home Screen |
| Boot, Metal on lavapipe | Home Screen | Home Screen | Home Screen |
| Settings opens, CPU | 0 of 9 taps | 0 of 11 | 11 of 11 |
| Settings opens, Metal | 0 of 8 taps | 0 of 10 | 10 of 11 |
| Guest tests that fail | none | none | none |

All of it is run [49178405878] (`57a47e6`), green on all three; artifacts `logs-<device>`. The same
commit passes the Test workflow ([49178405900]) and the APK workflow ([49178405946]).
`locktest (host)` is listed as failed there because that workflow does not build it; Test does.

**GitHub has stopped the runs.** The last one, [49182969243], was cancelled after eight minutes with
the note "repository invocation blocked", which no one here asked for. GitHub does not document the
message. It was the 34th run on this fork since 13 December, and many of them fetched an 8 to 11 GB
firmware for each phone and then booted it over and over, so the likely reason is that use. Nothing
has been started since, and the commits after `57a47e6` were pushed with `[skip ci]`.

## Open: no app opens on iOS 18

What is known, from reading iOS 18's own code:

- The alert is SpringBoard's `SBApplicationSignatureVersionUnsupportedAlertItem`: its answer to trust
  state 9 of FrontBoard.
- FrontBoard gives state 9 for one error only, `0xe8008029` from `MISValidateSignature`: a code
  signature of a version that is no longer supported.
- It asks that only of an app that LaunchServices does not call a system app and whose profile it has
  as validated. Settings should be neither, so its LaunchServices record, which
  probably comes from installd, is the first suspect.
- libmis asks the kernel whether code is in the trust cache with AMFI call 95. ikernel does not
  implement it (`ENOSYS`). iOS 27 makes the call 1,228 times in a boot; iOS 18 never does.

What is not known: what the record says, and why. No fix is committed, as it would be a guess. The
run that was cut off was to say it: `lab/trust.sh` on the branch `ios18-lab` boots with
`OS_ACTIVITY_DT_MODE=1` for SpringBoard, lsd and installd, so FrontBoard logs the reason itself.

## Phase 0: the firmware

- One IPSW for iPhone11,2 (D321AP), iPhone11,4 (D331AP) and iPhone11,6 (D331pAP): 8,848,346,273 bytes
  (the plan said ~8.2 GB), sha1 `7f793d359f8bbaabd7658df731ed388664c68ea7`.
- ipsw.me lists this build as **no longer signed** (the plan says Apple still signs it). Apple's CDN
  still serves it, and nothing here needs a signature. If the CDN drops it, the app cannot download it.
- Laid out as iOS 27's: System volume `094-32673-023.dmg.aea` (6,710,886,400), OS cryptex
  `094-33029-023.dmg.aea` (1,677,721,600), both stored, and a device tree a board.
- Shared cache UUID `27b0ca49348e3c879f44c9b8acb8563f`, slide info v5, 3861 images, with dyld and a
  dynamic region in it: the formats fwprep and ikernel already know.
- Kernel: Darwin 24.6.0, `xnu-11417.140.69.706.24~1`, T8020.
- `fwprep install` broke nowhere in the unpacking. The first run ([49141934946]) was green and said
  nothing: two scripts had no executable bit and the steps hid it. Fixed in `f1167b5`; from then on
  install, `df`, `vm_stat`, `sw_vers`, `ioreg`, `mount` and the rest run.

## Phase 1: the machines

- `fwprep install -device iPhone11,2` / `iPhone11,6`; the app's welcome screen, Docker's
  `fetch-firmware.py` and the scripts offer both. iOS 27's iPhone 14 stays the default everywhere.
- The identity comes from the root's firmware (model, SoC, CPU family, Darwin and XNU versions,
  panel), not from a switch on the device: `tools/fwprep/identity.go`, `kernel/identity.*`.
- The app's screens were opened on an x86-64 emulator with a build that has no native parts: both
  phones are listed, and choosing the XS is remembered. The setup screens after that were not tried.

## Phase 2: fwprep

- `ios18CodePatches` (`tools/fwprep/cache.go`) are iOS 27's CPU rendering patches found again in this
  cache. One of them (`push_surface`) is not needed there. The words they replace are kept beside the
  cache, so ikernel puts them back for the GPU without knowing an iOS 18 address.
- iOS 18's launchd takes its jobs from `/System/Library/xpc/launchd.plist` too: the daemons fwprep
  prunes there are the ones that do not run.
- The audio libraries' clock constants have addresses of their own (`kernel/loader.cpp`,
  `set_counter_rate`). The runner's counter is 24 MHz, so there ikernel checks them and has nothing to
  write; a phone whose counter differs is the first real test.

## Phase 3: the ABI

- Sources compared (xnu-11417.140.69 and 12377): no message id or trap number means something else.
  What differs (`mach_vm_deferred_reclamation_*`, trap 63) ikernel implements for neither.
- iDroid's ABI tests, recorded on a real XNU 11417 (macOS 15.8.3, [49144719569], `logs-abi-xnu`): 13 of 16
  are as iOS 27's XNU. The three others are things iOS 27's kernel does and iOS 18's does not:
  - `madvise` over a range with a hole: 11417 leaves the pages before the hole alone;
  - `necp` descriptors: 11417 has no close-on-fork flag;
  - `setattrlist` with `FSOPT_RESOLVE_BENEATH`: 11417 does not know the option.

  No program of iOS 18 can depend on the newer behaviour, so nothing is chosen by firmware.
- ikernel under iOS 18 passes all 16 against the kept records, with the deviations already listed.

## Phase 4: boot on the CPU

Both phones reach the Home Screen. What was in the way:

- **iOS 18 could not read a touch.** It lays out a HID queue entry another way than iOS 27 (one
  header for all of an entry's events) and holds a digitizer's numbers in 16.16 fixed point, not
  doubles. `hid_pack_darwin24` in `kernel/iokit.cpp` converts every entry; `hidmotion` checks it in
  the guest on both releases, and passes.
- **SpringBoard chooses its first screen before it has read `SBDontLockEver`.** It does read
  `SBDontLockAfterCrash` in time, so `fwprep data` sets that as well.
- **The tap that did nothing was the test's fault**, on iOS 27 too: it aimed at the app's name, which
  is not a target. It aims at the icon now.
- The low battery alert was the test's too: it sent no battery reading.

iOS 18 reacts to nothing for about the first minute after its Home Screen comes up (run
[49177446059]): the touches arrive, SpringBoard is busy. After that the home gesture and a long press
work.

Still ending by themselves on iOS 18: `gpsd` (signal 5, "HAL connection Timeout", one to six times a
boot), `KaleidoscopePoster` (signal 11, once, CPU boots), and some widget and wallpaper extensions by
signal 9, as on iOS 27, probably by the system's own choice (not proven).

## Phase 5: GPU

The A12 profile works: iOS 18's Metal makes its device (no Apple7, no Apple8), and `metaltri` and
`metalfetch` draw every pixel right. The three things it refused before:

- **A 1D view of a 1D array texture**: fixed, `gpu/patches/metal2vulkan/0043-*`. Its test passes on
  lavapipe ([49178523074]).
- **A blend into `BGR10_XR_sRGB`** and **a texture of it**: not implemented, but nothing asks any more.
  Only the astronomy wallpaper did (`AegirPoster`), and fwprep now sets that app aside on iOS 18 as it
  did on iOS 27. An app that uses the format would still be refused.

What is still refused is the software GPU's own lack: ASTC sRGB textures, `R8UnormSRGB` and
`RG8UnormSRGB` on iOS 18, ASTC 4x4 on iOS 27.

**One boot of iOS 27 with Metal hung** at the Apple logo (run 49154044504, unchanged for ten minutes).
61 later boots, 28 of them iOS 18's, all came up in 21 to 25 s ([49178786480] and before), so it is rare
and its cause is unknown. `scripts/test-boot.sh` now puts the two drawing processes' stacks in
`boot.log` if a screen stays dark; that part has not run yet.

## Phase 6: guest components and app

The guest components build for iOS 18.0. The APK workflow makes an installable package: `iDroid-57a47e6`
of run [49178405946]. The one before it (`iDroid-54c14e7`) was installed on an Android 15 emulator on this
laptop: the welcome screen lists both phones at 8.4 GB, choosing the XS selects it, and nothing
crashed. "Start" was not pressed, so the download, the install and a boot from the app are untested.

## Not tested

- Anything on a real Android phone or a real GPU driver; the camera; `install-ipa.sh`'s choice of
  device (its syntax was checked, no more).
- The sizes `installWeights` and `storageNeeded` in `Device.java` are estimates.
- The commits after `57a47e6` together. The 1D view's patch has run by itself; `test-boot.sh`'s stack
  dump has only had its syntax checked.

## Next steps

1. Ask GitHub Support why run [49182969243] was blocked, and wait for the answer before starting
   another. If runs come back, let `ios18.yml` run by hand only: it fetches three firmwares a push.
2. Run `lab/trust.sh`, or the same options on a phone, and fix what makes Settings look like an old app.
3. Try the APK on a phone: install, boot and touch with a real GPU.
4. Before any merge upstream: drop `ios18-xs` from the push branches of `test.yml` and `apk.yml`, and
   expect a conflict in `stageSystemApps` with upstream's `2a235a4`.
5. Delete the branch `ios18-lab` when 2 is done: it is for experiments only.

[49141934946]: https://github.com/Tuan6b/iDroid/actions/runs/49141934946
[49144719569]: https://github.com/Tuan6b/iDroid/actions/runs/49144719569
[49177446059]: https://github.com/Tuan6b/iDroid/actions/runs/49177446059
[49178405878]: https://github.com/Tuan6b/iDroid/actions/runs/49178405878
[49178405900]: https://github.com/Tuan6b/iDroid/actions/runs/49178405900
[49178405946]: https://github.com/Tuan6b/iDroid/actions/runs/49178405946
[49178523074]: https://github.com/Tuan6b/iDroid/actions/runs/49178523074
[49178786480]: https://github.com/Tuan6b/iDroid/actions/runs/49178786480
[49182969243]: https://github.com/Tuan6b/iDroid/actions/runs/49182969243
