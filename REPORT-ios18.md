# iOS 18.7.9 (22H355) on iDroid, as an iPhone XS: where it stands

The bring-up's log. Updated after each CI run; the newest state is at the top.

## Firmware facts (Phase 0)

- One IPSW for iPhone11,2 (D321AP), iPhone11,4 (D331AP) and iPhone11,6 (D331pAP): 8,848,346,273 bytes,
  sha1 `7f793d359f8bbaabd7658df731ed388664c68ea7`. ipsw.me lists it as no longer signed; Apple's CDN
  still serves it, and nothing here needs a signature.
- Laid out as iOS 27's: System volume `094-32673-023.dmg.aea` (6,710,886,400), OS cryptex
  `094-33029-023.dmg.aea` (1,677,721,600), both stored, and a device tree a board.
- Shared cache UUID `27b0ca49348e3c879f44c9b8acb8563f`, slide info v5, 3861 images, with dyld and a
  dynamic region in it: the formats fwprep and ikernel know.
- Kernel: Darwin 24.6.0, `xnu-11417.140.69.706.24~1`, T8020.
