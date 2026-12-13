# iOS 18.7.9 (22H355) on iDroid, as an iPhone XS and XS Max

The bring-up's report, by phase of the plan. Everything below was measured on GitHub's arm64 Linux
runners (`.github/workflows/ios18.yml`) unless it says otherwise. **Nothing here has run on an
Android device yet**, and no one has looked at the picture: what the panel shows is known from
`tesseract`'s words and a count of lit pixels, as a picture of the firmware is not kept.

## Summary

iOS 18.7.9 installs and boots to its **Lock Screen** on the arm64 runner for both phones
(iPhone XS and XS Max), drawn by the CPU and also by Metal on a software GPU. It has **not**
been seen at the Home Screen yet, which is phase 4's goal. Two causes were found and fixed in the
last commit; **no boot has run with those fixes yet**: the push that carries this report starts one.

| | iPhone XS | XS Max | iPhone14,7 (iOS 27.2.1, to compare) |
| --- | --- | --- | --- |
| Install, `run.sh` | passes | passes | passes |
| Boot, CPU | Lock Screen | Lock Screen | Home Screen |
| Boot, Metal on lavapipe | Lock Screen with its wallpaper | the same | Home Screen |
| Guest tests that fail | `hidmotion` | `hidmotion`, `kqclear` (once, a race test) | none of the firmware's |

`locktest (host)` fails on all three only because this workflow does not build it; the Test
workflow does, and passes. All of it is run [49147700681] (`ba83487`), artifacts `logs-<device>`.
The same commit's Test workflow, run [49147700635], passes for iOS 27.

The two causes:

- **iOS 18 could not read a touch.** It lays out a HID queue entry another way than iOS 27 (one
  header for all of an entry's events) and holds a digitizer's numbers in 16.16 fixed point, not
  doubles. `hid_pack_darwin24` in `kernel/iokit.cpp` converts every entry. Read from iOS 18's IOKit;
  the conversion was run on this laptop against ikernel's structs. `hidmotion` now checks it in
  the guest too, on both releases.
- **SpringBoard chooses its first screen before it has read `SBDontLockEver`.** It does read
  `SBDontLockAfterCrash` in time, so `fwprep data` sets that as well.

**A doubt to keep in mind:** in the same run iOS 27 did not open Settings when tapped either. So
no touch has been shown to work on the runner on any firmware, and a tap that does nothing in the
next run may be the test's fault (`scripts/test-boot.sh`), not iOS 18's.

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

About 212 processes run, and the system stays up for the ten minutes it is given. `gpsd` dies once
a boot and is not started again. Some widget extensions end by signal 9, probably by the system's
own choice (not proven). What the screen showed is known from OCR and numbers only: the logs are
public, so no pictures are kept.

## Phase 5: GPU

The A12 profile works: iOS 18's Metal makes its device (no Apple7, no Apple8), and `metaltri` and
`metalfetch` draw every pixel right. `metalsurf` fails for turned surfaces on iOS 27 in the same
way, so that is the software GPU's or the host's. `metalblur` finds no kernel of that name in iOS 18.

Refused with iOS 18 and not with iOS 27 (`gpu/host.log`), **none fixed**:

- A blend into `BGR10_XR_sRGB` (pipeline `calliope_star_vsh`/`calliope_star_fsh`). This is why
  `AegirPoster`, the astronomy wallpaper, crashes: it asserts that the pipeline was made. fwprep
  sets this app aside on iOS 27; iOS 18 has it on the System volume, where that does not reach.
- A texture of `BGR10_XR_sRGB`.
- A 1D view of a 1D array texture.

## Phase 6: guest components and app

The guest components build for iOS 18.0. The app offers the phones and its parts all compile. The
first APK run, [49147700649], failed after the package was made: a fork has no version tags, and
the check took that message for a missing part. Fixed, not run yet.

## Not tested

- Anything on a real Android phone or a real GPU driver; the camera; `install-ipa.sh`'s choice of
  device (its syntax was checked, no more).
- The sizes `installWeights` and `storageNeeded` in `Device.java` are estimates.

## Next steps

1. Read the run this push starts: does `hidmotion` pass, and does `progress.log` show the Home Screen?
2. Find why a tap on Settings does nothing on iOS 27 on the runner, before judging iOS 18 by it.
3. Take the APK from the APK workflow's run and try it on a phone.
4. The three Metal refusals above, by the patch series (`gpu/README.md`).
5. Before any merge upstream, drop `ios18-xs` from the push branches of `test.yml` and `apk.yml`.

[49141934946]: https://github.com/Tuan6b/iDroid/actions/runs/49141934946
[49144719569]: https://github.com/Tuan6b/iDroid/actions/runs/49144719569
[49147700681]: https://github.com/Tuan6b/iDroid/actions/runs/49147700681
[49147700635]: https://github.com/Tuan6b/iDroid/actions/runs/49147700635
[49147700649]: https://github.com/Tuan6b/iDroid/actions/runs/49147700649
