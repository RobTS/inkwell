# Verso (Inkwell PoC)

[Verso](https://github.com/ShaderCompilation/Verso) is an e-reader for jailbroken Kindles: EPUB, PDF, CBZ/CBT, FB2, TXT and Markdown (and MOBI in this build), with crengine for books and FBInk for the screen. This entry is Verso 0.6.8 with [ShaderCompilation/Verso#118](https://github.com/ShaderCompilation/Verso/pull/118), which lets it run without Amazon's powerd, as under Inkwell, with MOBI support from the fork ([ShaderCompilation/Verso#150](https://github.com/ShaderCompilation/Verso/issues/150)), and with the fonts that Inkwell's Books downloads into `/mnt/us/fonts`. Verso's maintainer keeps #118 out of tree, so this build comes from the fork [jellydn/verso-inkwell](https://github.com/jellydn/verso-inkwell), which merges upstream `master` as it moves and lists its changes in `CHANGELOG.md`.

Screenshots of it on a Paperwhite 4 under Inkwell: [jellydn.github.io/verso-inkwell](https://jellydn.github.io/verso-inkwell/).

## Source

- Commit: [jellydn/verso-inkwell@2db0e9e6](https://github.com/jellydn/verso-inkwell/tree/2db0e9e6b22892b8cebf9772023e739ec5de6363), Verso `master` at b788d6cd plus the four commits of #118, then MOBI support and Books font folders:
  - 395e7748 Launcher: start where lipc is missing and `/mnt/us` is noexec
  - 29e62c8d Run on a Kindle without powerd: Verso's own sleep and wake from the power button, `wlan down`/`up` around each suspend, the frontlight through sysfs
  - 92ca69c3 Read Wi-Fi from `wlan0` without powerd
  - 5bffcc0b Settings → Display → Sleep after
  - 3c5e41cd Read MOBI books: the library lists `.mobi` with title, authors and cover, crengine opens them, and a DRM-protected MOBI shows the DRM notice
  - 2db0e9e6 Register fonts in subfolders of `/mnt/us/fonts` ([jellydn/verso-inkwell#2](https://github.com/jellydn/verso-inkwell/pull/2)), where Books saves its Get fonts downloads, one folder per family. Hidden folders and families an installed Verso font pack already has are skipped
- Licence: AGPL-3.0. The zip has Verso's `LICENSE` and the licences of its bundled parts in `verso/licenses/`, `verso/bin/` and `verso/fonts/`.
- The release is not signed with Verso's release key, and it has no `latest.json` asset, so Verso's own updater does not pick it up.

## Build

The zip comes from Verso's `scripts/package.sh`. Checkout with submodules, on macOS (Apple silicon):

```sh
git clone --recurse-submodules https://github.com/jellydn/verso-inkwell && cd verso-inkwell
git checkout 2db0e9e6b22892b8cebf9772023e739ec5de6363 && git submodule update --init --recursive
export RUSTUP_TOOLCHAIN=1.100.1   # rustc 1.100.1, with the armv7-unknown-linux-musleabihf target
VERSO_RELEASED=2026-12-27 scripts/package.sh --out pkg
shasum -a 256 pkg/verso-0.6.8.zip
```

The build uses cargo-zigbuild 0.17.1 with zig 0.17.1. `package.sh` also needs GNU `realpath` (coreutils) and `readelf` (binutils) on `PATH`. `VERSO_RELEASED` fixes the date in the zip's `latest.json`, the only part that depends on the build day. A second packaging with that date gave the same zip.

| File | SHA-256 |
|---|---|
| `verso-0.6.8.zip` | `3c4ea9e4ef3e5825b13b097865193b8652bf465b27414b71fc0cbb57711742d9` |

Assets: [pre-release v0.6.8-inkwell-poc4](https://github.com/jellydn/verso-inkwell/releases/tag/v0.6.8-inkwell-poc4).

## What it installs and uses

- Unpacks the zip's `verso/` folder into `/mnt/us/verso` (100 files), which it owns. The zip's `extensions/` (KUAL) and `documents/` (Amazon library launcher) parts are not installed: Inkwell needs neither.
- Keeps its books index, settings, reading state and logs in `/mnt/us/verso`. Remove keeps the files that changed after the install.
- Home entry: `Verso|book|sh /mnt/us/verso/verso.sh inkwell`.
- Runs as root. While open it takes the screen and touch, and gives them back on exit. Under Inkwell it puts the Kindle to sleep itself (writes `mem` to `/sys/power/state`), turns the frontlight off and on through sysfs, and runs Inkwell's `/usr/local/bin/wlan down` before each suspend and `wlan up` after it.
- Network: over the home screen's Wi-Fi, for what the reader asks for, such as progress sync and dictionary downloads. It turns Wi-Fi off and on only around a sleep.
- The frontlight table is measured on a PW4. On a PW3 the reader is untested, so the catalog permits installation on PW4 only in either Inkwell edition.

## Tests

Kindle Paperwhite 4, firmware 5.18.1, Inkwell PW4 image built from #40 at 6c49baf with the #52 and #53 installer. The `verso` binary on the Kindle had the same hash as the one in the poc2 zip. The MOBI reading test ran on a `scripts/deploy.sh` build of 3c5e41cd, which has a different binary hash from the zip's; the catalog test below ran this zip's own binary.

- Start from Inkwell home, open a book, page turns, frontlight and touch.
- Sleep on the power button and after 5 minutes idle (Sleep after), then wake on the button: the book page came back, and Wi-Fi came back with its address (Inkwell's own.log showed `wlan down` and `wlan up` around each suspend).
- Progress sync and a dictionary download over Inkwell's Wi-Fi.
- Exit back to Inkwell home with Wi-Fi up.
- MOBI, on 3c5e41cd: 16 DRM-free MOBI books listed with covers, and a text book and a picture book opened and turned pages.
- Books fonts, on a `scripts/deploy.sh` build of #2: after Books downloaded NV Bitter and Libron into `/mnt/us/fonts`, Text → Font listed NV Bitter and Libron only once, and a page rendered in NV Bitter. A deploy build of 2db0e9e6 then started from home with no warnings in the log.

On a computer: the merged `inkwell-apps` read this manifest with `show`, and `install verso --expect` into a scratch root downloaded the zip, checked its SHA-256 and wrote 100 files and the home line. For poc3, `update verso` from the poc2 entry (`0.6.8+pr118.2`) in a scratch root replaced the 100 files with this zip's. On the Kindle, version `0.6.8+pr118` installed into and was removed from a scratch root under `/mnt/us/linux`.

Catalog install on the PW4, into the real `/mnt/us/verso` (the manual install moved aside): `install verso` from the poc2 entry wrote 100 files and the home line; `update verso` to this entry wrote 100 files with the binary from this zip, kept one home line, and Verso started from that home icon, showed its first-run setup and listed the library, MOBI books included; it exited back to home; `remove verso` took out its files and home line and kept only what the run had written (`data`, `cache`, the log).

Still to test: a PW3. A Kindle that already has Verso in `/mnt/us/verso` from a manual install refuses the catalog install (`/mnt/us/verso/LICENSE already exists and is not this app's`); the owner must move that folder away first.
