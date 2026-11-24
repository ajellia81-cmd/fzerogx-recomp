# Build40: original 2D comparison

Requested comparison against accepted build39. Game Options > Screen Mode should be set to Widescreen.

The optional FZGX_IOS_RAW_2D CMake option defaults OFF. This request enables it for the IPA only. With it enabled the renderer leaves all orthographic UI states, viewport/scissor placement and feedback placement unchanged. Full-screen world cameras (and split-screen world cameras) retain expanded field of view. The copied sprite-record badge scale adjustment is bypassed. Existing fixed 16:9 menu output and original-aspect movie/flat presentations are retained.

All corrected rendering code remains available in normal builds. Item ordinal optimizations, lifecycle audio recovery, foreground haptics, interpolation and original game Widescreen behavior remain intact. No settings/save migration.

Verification runs only on GitHub Actions macOS: existing corrected-renderer/session fixtures, plus actual-renderer raw-mode fixtures checking bitwise unchanged orthographic states/vertices across all modes and native families, wide world camera aspect and unchanged menu camera framing, then full ARM64 device compile and unsigned package audit. This comparison intentionally does not assert corrected visual proportions.

Source baseline: 1073fd05c75a2aa543f5fe88dde60a59a7577622.
