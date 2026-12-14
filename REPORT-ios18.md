# iOS 18.7.9 (22H355) on iDroid, as an iPhone XS and XS Max

The bring-up's report, by phase of the plan. Everything below was measured on GitHub's arm64 Linux
runners (`.github/workflows/ios18.yml`) unless it says otherwise. **iOS has not been booted on an
Android device yet**, and no one has looked at its picture: what the panel shows is known from
`tesseract`'s words and a count of lit pixels, as a picture of the firmware is not kept.

## Summary

iOS 18.7.9 installs and boots to its **Home Screen** for both phones on the arm64 runner, drawn by
the CPU and by Metal on a software GPU, and answers touches. As the XS Max it also runs **on a real
phone, drawn by its GPU, and its apps open**. The runner's table below is from before the fix for
"Needs to Be Updated"; no run has been made with it since, because GitHub stopped the last one.

| | iPhone XS | XS Max | iPhone14,7 (iOS 27.2.1, to compare) |
| --- | --- | --- | --- |
| Install, `run.sh` | passes | passes | passes |
| Boot, CPU | Home Screen | Home Screen | Home Screen |
| Boot, Metal on lavapipe | Home Screen | Home Screen | Home Screen |
| Settings opens, CPU | no | no | 11 of 11 taps |
| Settings opens, Metal | no | no | 10 of 11 taps |
| Guest tests that fail | none | none | none |

The alert stays up once it is there, so iOS 18's "no" is one real try a boot: four in all.

All of it is run [49178405878] (`57a47e6`), green on all three; artifacts `logs-<device>`. The same
commit passes the Test workflow ([49178405900]) and the APK workflow ([49178405946]).
`locktest (host)` is listed as failed there because that workflow does not build it; Test does.

**GitHub stopped the last run.** [49182969243] was cancelled after eight minutes with the note
"repository invocation blocked", which no one here asked for. GitHub does not document the message. It
was the 34th run on this fork since 13 December, and many of them fetched an 8 to 11 GB firmware for
each phone and then booted it over and over, so the likely reason is that use. Whether the next run
would be stopped too is not known: none has been started since, and what came after `57a47e6` was
pushed so that it starts none (`[skip ci]`).

## On a real phone

An Android 16 phone with a Snapdragon 7 Gen 4 (Adreno, the phone's own driver), 14 December, XS Max:

| | `iDroid-57a47e6` (CI's) | the same, with `b15c6f9`'s ikernel built on the laptop |
| --- | --- | --- |
| Unpack the firmware | 2 min 23 s | 2 min 30 s |
| First boot to the Home Screen | about 2 min | 1 to 2 min |
| Apps | "Needs to Be Updated" for almost every one | open; Camera crashes |
| How it ended | shut down by hand | still running |

- **The fix works.** What opened is what the phone's user saw; the log has Camera's own process.
- KNOWN-ISSUES.md says this chip fails the GPU check (tiann/iDroid#61). Here it passed, both times, and
  no pipeline was refused in the second boot (`attachment format 542` was, twice, in the first).
- **Camera** ends on `NSInvalidArgumentException` (a nil object in an array). Likely cause, not
  proven: `fwprep`'s camera profile is for `CMCapture.framework/D27`, the iPhone 14's, and iOS 18 for
  these phones has no such directory, so it is not written (`tools/fwprep/camera.go`).
- `gpsd` crashed three times (signal 5), as on the runner.
- **It is slow**, most of all at first. In the seconds with steady drawing the median was 24 frames a
  second, and 51 in the last 30 of them; the best was 87. Six minutes in, ikernel and iOS took 2.4 cores
  and the GPU's host 0.6, with 2.8 of 8 idle. The phone was hot (thermal status 3 to 4) and had some
  6 GB swapped out. The early figures are too low: a script watching the logs was scanning iDroid's
  files over and over in those minutes.
- **The picture comes late**: from the frame iOS hands over to the picture being ready took 34 ms at the
  median, 178 ms or more in a tenth of the readings and 995 ms at worst, over the first nine minutes.
  The XS Max draws the most pixels of the phones, and the app offered its lower resolution to the
  iPhone 14 only. `5c0a77e` offers it to both XS models (the Max at 828x1792, the iPhone XR's); its
  sizes are tested.
- **At 2x everything was 1.5 times too big.** iOS saves MobileGestalt's answers at its first boot, the
  screen's scale among them, and later checks its own version only (`_MGRebuildCache`): the phone's copy
  still said 3. The app now deletes that copy when the drawing size differs from the last boot's. The
  iPhone 14's 2x and other widths come the same way, so iOS 27 should have had this too (not tried).
  With the fix the phone's copy went from 3 to 2 and from 458 to 305 ppi, and its user sees the normal
  size.
- **Motion**, frames a second in the seconds that drew (the sessions did different things, and the
  first had the script above running):

  | | median | busiest quarter | swap to picture, worst tenth |
  | --- | --- | --- | --- |
  | 3x, 120 Hz | 30 | 59 | 267 ms |
  | 3x, 30 Hz limit | 18 | 29 | 31 ms |
  | 2x, 60 Hz limit | 36 | 52 | 34 ms |

- **What is full is the processor**: 5 to 7 of the phone's 8 cores in use, their limits about a tenth
  down from the heat. iDroid had 2.5 to 4 of them. `kswapd0` was at 0.7 of one (some 5 GB swapped out).
- **`appprotectiond` never stopped**: 0.55 to 0.6 of a core, and `launchd` 0.2 with it. It keeps a
  connection to `com.apple.dmd` and makes another at once when that fails, and fwprep had `dmd` off.
  It starts on demand now, as `intelligentroutingd` and `generativeexperiencesd` do for the same reason;
  fwprep's tests for this pass on the phone. Booted with it, three minutes after the Home Screen:
  `appprotectiond` 0, `launchd` 0.02 of a core, `dmd` there and idle, and 3.0 to 4.4 of the phone's cores
  in use against 6.3 to 7.1 before (two readings of 10 s each, not of the same actions).
- **Files crashes** as it opens (`DOCBrowserNavigationDataSource.swift:936`). Not looked into.
- **iOS 18's connections work.** Its own services (`itunesstored`, `trustd`, `geod`, `locationd`, `mobileassetd`)
  held connections to port 443 outside the phone, each matched to its process, and the app's Network
  diagnostics passed: en0's IPv4, libc's `getaddrinfo` and HTTPS. iOS shows Wi-Fi off all the same, as iOS 27
  does (KNOWN-ISSUES.md).
- **The App Store still says it cannot connect**, though its own daemon has a connection. The cause is
  not found, nor was it checked whether iOS tells the store that it is offline, as people report
  upstream for iOS 27 (tiann/iDroid#210). Upstream has this failure on iOS 27 too, after
  the store's daemons were given back (tiann/iDroid#859), and what the store serves is encrypted and
  would not run. An unencrypted `.ipa` goes in by sharing it to iDroid.

## Why no app opened on iOS 18

The alert is the one SpringBoard has for a **32-bit app**, from reading iOS 18's code:

1. SpringBoard shows it for an app whose `compatibilityState` in LaunchServices is 2.
2. installd gives 2 to an app whose program does not match this CPU (`MIMachOFileMatchesMyArchitecture`).
3. It asks the kernel: it writes the program's CPU type to the sysctl `kern.grade_cputype` and reads
   back a grade, where 0 is "does not run here".
4. ikernel did not know the name. It kept the value, said the call had worked and left the answer at 0.

The boot log agrees: `kern.grade_cputype (unknown: settable)` 1,035 times in an iOS 18 phone's first boot,
and never in iOS 27's. So this should have hit every app, not Settings alone.

`kern.grade_cputype` now answers from what ikernel's loader runs, arm64e before arm64, on every firmware.
Apps open with it on a real phone (above). `bootfixes` checks it in the guest and has not run yet. A
root that booted without the fix probably keeps the old answer in LaunchServices' database: the phone
had a fresh install, so this was not tried.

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

- The fix on the iPhone XS (iPhone11,2) and, on iOS 27, that nothing changed: no run since.
- The rest of what came after `57a47e6`: the 1D view's patch has run by itself; `test-boot.sh`'s stack dump
  has only had its syntax checked.
- Sound and rotation on iOS 18; `install-ipa.sh`'s choice of device (its syntax was checked,
  no more).
- The sizes `installWeights` and `storageNeeded` in `Device.java` are estimates.

## Next steps

1. Ask GitHub Support why run [49182969243] was blocked, and wait for the answer before starting
   another. If runs come back, let `ios18.yml` run by hand only: it fetches three firmwares a push.
2. Run `ios18.yml`: does `bootfixes` pass, do apps open on both phones, and is iOS 27 as it was?
3. The XS Max at 2x on the phone: how much later is the picture than iOS's frame, against the figures above?
   Then the camera's profile for iOS 18's phones.
4. Before any merge upstream: drop `ios18-xs` from the push branches of `test.yml` and `apk.yml`, and
   expect a conflict in `stageSystemApps` with upstream's `2a235a4`.

[49141934946]: https://github.com/Tuan6b/iDroid/actions/runs/49141934946
[49144719569]: https://github.com/Tuan6b/iDroid/actions/runs/49144719569
[49177446059]: https://github.com/Tuan6b/iDroid/actions/runs/49177446059
[49178405878]: https://github.com/Tuan6b/iDroid/actions/runs/49178405878
[49178405900]: https://github.com/Tuan6b/iDroid/actions/runs/49178405900
[49178405946]: https://github.com/Tuan6b/iDroid/actions/runs/49178405946
[49178523074]: https://github.com/Tuan6b/iDroid/actions/runs/49178523074
[49178786480]: https://github.com/Tuan6b/iDroid/actions/runs/49178786480
[49182969243]: https://github.com/Tuan6b/iDroid/actions/runs/49182969243
