# Sudoku

Number puzzles made on the Kindle, in four levels, with notes, undo and a mistake check. It works offline and saves after every move. See the [screenshots and instructions](https://github.com/MitchellHayes/inkwell-sudoku).

## Build and provenance

- Source: [MitchellHayes/inkwell-sudoku@58fd8c8](https://github.com/MitchellHayes/inkwell-sudoku/tree/58fd8c85836f73f626646f2da002691cfa2c6bf6), MIT licensed.
- It compiles against unmodified Inkwell headers and stb_truetype at 7a5adec5e076bedd1cb4b16a011cd8d01ca54109. No patches.
- Toolchain: Zig 0.16.0, with its bundled clang and musl. The result is one static ARM hard-float program.

```sh
git clone https://github.com/MitchellHayes/inkwell-sudoku
cd inkwell-sudoku
git checkout 58fd8c85836f73f626646f2da002691cfa2c6bf6
pip install ziglang==0.16.0
./build.sh
./test.sh   # Linux only
```

Two builds in different folders gave the same file.

| File | SHA-256 |
|---|---|
| `sudoku` | `d2e82ceedcda61bd19027eb6f72de317f46900245ee2b8b304d34d010144a2ff` |
| `LICENSES.txt` | `d1e85da5e33987cf258a6614ccdc58767145aee4f9f6e3a4ddd6e58edc507089` |

## What it installs and uses

- Writes `sudoku` and `LICENSES.txt` in `/usr/local/apps/sudoku`.
- Saves the game and the number of solved puzzles in `/mnt/us/sudoku/game.txt`. Removing the app keeps that folder.
- Home entry: `Sudoku|drop|/usr/local/apps/sudoku/sudoku`.
- Runs as root, and uses touch, the framebuffer, and Inkwell's sleep and frontlight handling. No network use.

## Tests

On a Paperwhite 4, firmware 5.18.1, Inkwell 1.9.0 PW4 edition:

- Installed, launched, exited and removed through Settings → Apps. Played on Easy and Expert with notes and Check, and slept/woke in the middle of a puzzle. An independent PW4 tester also verified the pinned hashes and ran the game.

On a computer:

- 8,000 generated puzzles each had one solution and the right level.
- 20,000 random taps on a simulated screen, on a native build and an ARM build under QEMU, including saves, restarts and damaged save files.
- Inkwell's `inkwell-apps` installed, updated and removed this entry in a scratch root, with local copies of the files. The save folder and other home entries survived.

Still to test on the Kindle: updating through Settings → Apps. The PW3 and the common edition are untested, and the manifest leaves them out.
