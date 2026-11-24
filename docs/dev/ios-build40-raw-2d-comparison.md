# Build40: original 2D comparison

Requested comparison against accepted build39. Game Options > Screen Mode should be set to Widescreen.

The optional FZGX_IOS_RAW_2D CMake option defaults OFF. This request enables it for the IPA only. With it enabled the renderer leaves all orthographic UI states, viewport/scissor placement and feedback placement unchanged. Full-screen world cameras (and split-screen world cameras) retain expanded field of view. The copied sprite-record badge scale adjustment is bypassed. Existing fixed 16:9 menu output and original-aspect movie/flat presentations are retained.

All corrected rendering code remains available in normal builds. Item ordinal optimizations, lifecycle audio recovery, foreground haptics, interpolation and original game Widescreen behavior remain intact. No settings/save migration.

Verification runs only on GitHub Actions macOS: existing corrected-renderer/session fixtures, plus actual-renderer raw-mode fixtures checking bitwise unchanged orthographic states/vertices across all modes and native families, wide world camera aspect and unchanged menu camera framing, then full ARM64 device compile and unsigned package audit. This comparison intentionally does not assert corrected visual proportions.

Source baseline: 1073fd05c75a2aa543f5fe88dde60a59a7577622.

## Delivered

Source commit: b9d66cde930789e1d199c0bf45e23255089d89ad.
macOS device workflow 45326675180 and runtime workflow 45326675171 both succeeded. Saved device compile log confirms -DFZGX_IOS_RAW_2D. Downloaded package: ARM64, build40, seven files, ZIP CRC passed, no signing payload or private disc/save/log/key files.

IPA: FZeroGX-iOS-build40-raw-2d-unsigned.ipa (14,973,064 bytes).
SHA256: 05726c93d2a3b067caa9b3479b79fec9766057875fd89eceae19cf97860ff77f.
Library ID: libfile_0d5901f5731c8191b13a9a2b708668d5.

Physical-device visual comparison remains with the user.
