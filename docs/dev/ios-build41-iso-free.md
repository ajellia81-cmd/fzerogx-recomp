# Build41: ISO-free repeat builds

Accepted Build40 presentation remains the default: expanded world cameras, raw original 2D submissions, menu16:9, movie/logo original aspect. All previous Item performance, interpolation, haptics and audio behavior remains intact.

## Durable minimum inputs

A one-time macOS job (45944180163, commit0127206008b54397ba68bd1a462586e0015e4870) received only the original disc, verified the pinned main executable, and extracted the canonical prelinked executable plus its rels/relocs/syms metadata. Recompiling the restored package reproduced every generated C/header byte identically to the prior build path.

Only those four minimum files are retained inside ios/private-build-inputs.enc (2,102,632bytes). No ISO, memory card, game art/audio/movie payload, plaintext generated source, or decryption key is committed. The encrypted package persists in git rather than an expiring Actions artifact or cache. It contains executable code/data required by the recompiler, not an entire disc.

AES256-CBC with PBKDF2-SHA256(200000) and independent PBKDF2-derived HMAC-SHA256 authenticates the encrypted envelope before decryption. Every file is additionally size/hash checked against the authenticated manifest and the pinned game/core revision. Only a fixed four-file allowlist is restored.

The existing ICLOUD_SOURCE_ID repository secret is now used solely as the private encryption passphrase; its value remains useful after the iCloud file/share is deleted. Restoration performs no iCloud requests. A dedicated FZGX_BUILD_INPUT_KEY secret can replace it only after resealing the package. Do not delete/change the encryption secret without resealing. The memory-card secret is unused.

## Repeat builds

Normal device workflow restores the encrypted input, asserts no disc/save is present, regenerates current C with current recomp patches and UI/Item hooks, and compiles on a GitHub Actions macOS runner with GAME_ISO empty. No host bootstrap, original ISO download, memory card or expiring private artifact is required.

ios/prepare_prelinked_build.py adds a guarded input option to the pinned submodule during configure, leaving the submodule git revision and original disc path unchanged. The original extraction path remains available for an intentional new baseline.

Game-dependent headless route captures still require an original disc at runtime; they are not part of the default repeat build. ROM-free rendering/lifecycle fixtures, authenticated-input tests and full real device linking continue on macOS. App installation/play still uses the user's already imported local game data and saves.

The one-time preparation workflow is retained for explicit regeneration only. It does not run during ordinary builds. Runtime game data and latest saves should be backed up independently.
