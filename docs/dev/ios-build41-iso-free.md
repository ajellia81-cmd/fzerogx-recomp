# Build41: ISO-free repeat builds

Accepted Build40 presentation remains the default: expanded world cameras, raw original 2D submissions, menu16:9, movie/logo original aspect. All previous Item performance, interpolation, haptics and audio behavior remains intact.

## Durable minimum inputs

A one-time macOS job (45944180163, commit0127206008b54397ba68bd1a462586e0015e4870) received only the original disc, verified the pinned main executable, and extracted the canonical prelinked executable plus its rels/relocs/syms metadata. Recompiling the restored package reproduced every generated C/header byte identically to the prior build path.

Only those four minimum files are retained inside ios/private-build-inputs.enc (2,102,632bytes). No ISO, memory card, separate disc resource files, plaintext generated source, or decryption key is committed. The encrypted package persists in git rather than an expiring Actions artifact or cache. It contains executable code/data required by the recompiler, not an entire disc.

AES256-CBC with PBKDF2-SHA256(200000) and independent PBKDF2-derived HMAC-SHA256 authenticates the encrypted envelope before decryption. Every file is additionally size/hash checked against the authenticated manifest and the pinned game/core revision. Only a fixed four-file allowlist is restored.

The existing ICLOUD_SOURCE_ID repository secret is now used solely as the private encryption passphrase; its value remains useful after the iCloud file/share is deleted. Restoration performs no iCloud requests. A dedicated FZGX_BUILD_INPUT_KEY secret can replace it only after resealing the package. Do not delete/change the encryption secret without resealing. The memory-card secret is unused.

## Repeat builds

Normal device workflow restores the encrypted input, asserts no disc/save is present, regenerates current C with current recomp patches and UI/Item hooks, and compiles on a GitHub Actions macOS runner with GAME_ISO empty. No host bootstrap, original ISO download, memory card or expiring private artifact is required.

ios/prepare_prelinked_build.py adds a guarded input option to the pinned submodule during configure, leaving the submodule git revision and original disc path unchanged. The original extraction path remains available for an intentional new baseline.

Game-dependent headless route captures still require an original disc at runtime; they are not part of the default repeat build. ROM-free rendering/lifecycle fixtures, authenticated-input tests and full real device linking continue on macOS. App installation/play still uses the user's already imported local game data and saves.

The one-time preparation workflow is retained for explicit regeneration only. It does not run during ordinary builds. Runtime game data and latest saves should be backed up independently.

## Verified delivery

Source: 9f35e01b5b7bb6f3c764ed328d4a317ce418f742.
Complete ISO-free macOS device run45944517461 and runtime check45944517474 succeeded. The device workflow received no ISO/save share URL and performed no original download or host bootstrap. Authentication/roundtrip/core-mismatch/tamper tests and existing renderer/lifecycle fixtures passed. Full real game compilation/linking and unsigned package audit passed.

Delivered IPA: FZeroGX-iOS-build41-iso-free-unsigned.ipa, 14,973,065bytes; seven bundle files, ARM64, no signature or private input files; ZIP CRC passed.
SHA256: b56663d86858e921084cf3327a871b61de648dc07b1535fc13dab188d759cfab.
Library ID: libfile_aa0333c7de9c8191ab8228596b614339.

The owner can delete the iCloud-shared ISO and memory-card source files without preventing later normal builds. Existing installed Build40 can continue to be used; app-imported game data and current in-app saves are separate and must remain available for play.
