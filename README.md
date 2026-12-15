# KoboChess

**Offline chess for Kobo Clara BW, launched directly from NickelMenu.**

[![Desktop build and tests](https://github.com/mosestyle/KoboChess/actions/workflows/desktop.yml/badge.svg)](https://github.com/mosestyle/KoboChess/actions/workflows/desktop.yml)

Play against Stockfish or another person on a large chessboard with compact controls, automatic saving and English or Swedish text.

[Release candidates](https://github.com/mosestyle/KoboChess/releases) | [Report a problem](https://github.com/mosestyle/KoboChess/issues) | [Build workflow](.github/workflows/arm.yml)

> **0.3.5 is withdrawn. Do not install the monochrome experiment.** Physical testing showed much worse afterimages and responsiveness. Its framebuffer capture also contains corrupted regions. The owner has been restored to the verified pre-experiment 0.3.4 binaries, with the save preserved. The original background-afterimage problem remains unresolved. Automated tests did not detect the physical display regression. Releases remain drafts.

## Screenshots

Actual application captures from the offscreen Qt test environment at 1072 x 1448. E-Ink refresh behavior must be assessed on the reader.

<p align="center">
  <img src="docs/screenshots/board.png" width="360" alt="Opening position and compact controls">
  <img src="docs/screenshots/gameplay.png" width="360" alt="Game in progress with legal move highlights">
</p>

<details>
<summary>Settings</summary>

![Settings dialog](docs/screenshots/settings.png)

</details>

## Features

- Stockfish 11 through UCI, nine difficulty settings and a local fallback engine.
- Computer and two-player modes, White, Black or random side selection. New game remembers the selected option, including Random, separately from the resolved color.
- Undo, redo, hints, board rotation and optional legal move highlights.
- Castling, en passant, four promotion choices, checkmate, stalemate and draw handling.
- Automatic saving and recovery, English and Swedish interfaces.
- A clock at the upper left and previous/next history arrows at the upper center.
- Left-edge vertical swipes adjust frontlight brightness during play.
- New game occupies the left half of the bottom row, with Settings and Refresh below Hint and Flip.
- A large board with two compact control rows.
- Bundled ARM application, Qt runtime, fonts and engine for offline play.

**Refresh** repaints the complete current position through the Kobo Qt platform plugin. After Qt flushes its repaint, the supervisor explicitly requests a full-panel GC16 flashing update without changing pixels. The separate black-white clearing cycle has been removed. The game, selection and move history are preserved. In 0.3.6 ordinary Qt redraws no longer request flashing updates, and there is no delayed startup Refresh. The grayscale format and waveform choices are unchanged. Physical behavior requires confirmation.

## Compatibility

| Component | Current target |
| --- | --- |
| Reader | Kobo Clara BW N365, FBInk device ID 391 |
| Reference firmware | 4.46.23852 |
| Application | C++14, Qt Widgets 5.15.19 |
| CPU and ABI | ARMv7-A, NEON, hard-float |
| Launcher | Existing NickelMenu installation |
| Engine | Stockfish 11, one thread, 8 MiB hash |

Firmware versions are logged instead of rejected solely by version number. Only the reference firmware has been checked against the runtime dependencies. Other firmware versions and reader variants have not been verified. The supervisor still checks the model, geometry, pixel layout and orientation.

KOReader is optional and is not required by the application.

## Install

1. Back up your reader and any existing `.adds/kobochess/game.json`. Check that NickelMenu works.
2. Download the complete installation ZIP and its SHA-256 file from the [latest release](https://github.com/mosestyle/KoboChess/releases/latest).
3. Extract the ZIP on your computer. Enable hidden-file visibility to see `.adds`.
4. Connect the reader by USB. Copy only `.adds/kobochess/` and `.adds/nm/kobochess` to the corresponding locations at the reader's root. Keep existing menu files.
5. Safely eject and disconnect USB. Open **KoboChess** from NickelMenu. Fully restart the reader if an updated launcher appears to be ignored.

The reader normally displays **Connected and charging** while USB storage is exposed. Disconnect USB before playing. Installation takes about 20 MB on the reader. Keep the source archives and license notices on your computer.

Check the downloaded archive against its supplied checksum.

```powershell
Get-FileHash .\KoboChess-v0.3.6-KoboClaraBW.zip -Algorithm SHA256
```

On Linux, use the supplied checksum file. After extraction, the contents can also be verified.

```sh
sha256sum -c KoboChess-v0.3.6-KoboClaraBW.zip.sha256
# From the extracted directory
sha256sum -c SHA256SUMS
```

## Play and exit

Tap a piece and its destination. **New game** opens opponent, side and difficulty options. **Settings > Language > Svenska** switches to Swedish.

Use **Exit / Avsluta** at the upper right before putting the reader to sleep, closing its cover or connecting USB. On the tested firmware, Nickel owns the physical power and cover inputs, so these controls cannot be relied on while playing.

The supervisor pauses Nickel and its watchdog during play. This prevents Nickel from displaying its home screen or PIN dialog over the game and from treating intercepted chess taps as inactivity. A separate recovery process restores the saved panel image and resumes Nickel if the supervisor crashes or stops responding. There is no inactivity timeout while KoboChess is open, including when you leave the board untouched. Exit explicitly when finished.

The owner reported remaining sleep and ghosting issues in 0.3.1. The 0.3.2 corrections require physical verification. Extended battery, suspend/resume and crash-recovery testing across devices remains ongoing. A normal reader restart remains the recovery path if Nickel does not respond.

The header arrows browse past positions without undoing moves or changing the saved game. Step forward to the latest position to resume play. Undo and redo retain their game-editing behavior and are disabled during history review.

Tapping another friendly piece or an invalid destination clears the current selection. Tapping a legal destination still makes the move.

Swipe vertically within the leftmost 5% of the board area to change brightness. A short tap there still selects a square. The hardware brightness path uses the same NTX intensity ioctl documented in [KOReader's Kobo frontlight implementation](https://github.com/koreader/koreader-base/blob/master/ffi/kobolight.lua). Warmth is left unchanged, and Nickel's settings file is read without modification. Hardware brightness behavior requires device testing.

Stockfish has bounded thinking times and no pondering. Difficulty settings are not calibrated to Elo ratings. An engine timeout, illegal reply or startup failure activates the internal engine.

Fivefold repetition and 75 moves produce automatic draws. Threefold repetition and 50 moves can be claimed in the current position. Claims based on a planned next move are not implemented. Insufficient-material detection covers the basic cases. Redo history is limited to the current session.

## Update, remove or troubleshoot

**Update** with the application closed. Save a copy of `game.json`, replace application files and restore the save. Packages never contain a player's save file.

**Remove** with the application closed. Back up your save, then delete only `.adds/kobochess/` and `.adds/nm/kobochess`.

**If startup fails**, reconnect USB and read `.adds/kobochess/launch.log`. Include the log, exact reader model and full firmware version when reporting a problem.

**If the application hangs**, allow about 45 seconds for independent recovery. Keep a working restart method for initial testing. If both supervisor and recovery process are forcibly terminated together, a reader restart may be needed.

## Display policy

The existing fast partial-update modes are preserved for moves, taps and small UI changes. GC16 flashing is requested only by the existing full-screen update path, including the manual Refresh action. Light squares are RGB 255/255/255. Qt owns all drawing. The supervisor additionally requests an explicit GC16 refresh at startup and on manual Refresh, without replacing pixels. It only restores the saved Nickel image after the application has exited.

This policy replaces the 0.3.2 black-white clearing cycle after the owner reported that it worsened ghosting. There is no new wait or slower waveform forced on ordinary moves and taps. E-Ink appearance requires a physical test and cannot be established from offscreen screenshots. See [FBInk waveform documentation](https://github.com/NiLuJe/FBInk/blob/master/fbink.h).

## Temporary display diagnostics

The blank-book comparison did not improve the reported ghosting and has been removed. The next diagnostic step reads the visible framebuffer without writing pixels or changing update modes. Create `.adds/kobochess/diagnostics.enable` to arm a one-shot capture. Start the game, leave it visible for at least 20 seconds, then Exit and reconnect USB. The helper writes `diagnostic-frame.ppm`, `diagnostic-frame.raw` and `diagnostic-frame.json`, then removes the marker after success. It reads `/dev/fb0` with read-only open and mmap, handles channel layout, row stride and pan offsets, and never writes pixels or changes display modes. The helper runs once in a separate process after eight seconds. Normal move-update waveforms are unchanged. Captures stay on the reader and are not uploaded automatically.

## Build and test

Use Linux x86-64, such as Ubuntu 24.04. Prerequisites are listed in the [ARM workflow](.github/workflows/arm.yml). Initial dependency downloads require network access.

```sh
cmake -S . -B build/core -DCORE_ONLY=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build/core
ctest --test-dir build/core --output-on-failure

cmake -S . -B build/desktop -DCMAKE_BUILD_TYPE=Release
cmake --build build/desktop -j2
ctest --test-dir build/desktop --output-on-failure
python3 tests/launcher.py
python3 tests/supervisor.py

bash scripts/arm.sh
```

Run `build/desktop/kobochess --windowed` for desktop use. `KOBOCHESS_DATA` selects a writable data directory. `KOBOCHESS_ENGINE` selects the engine executable.

The ARM build pins the toolchain and dependency revisions, builds Qt and its Kobo platform plugin together, then verifies ELF attributes, dependencies and symbol versions against reference firmware. QEMU exercises the core, GUI, plugin loading, synthetic touch and ARM Stockfish. A FAT32 round-trip checks installation layout and preservation of an existing save and menu configuration. Packages are written to `build/dist/`.

The desktop workflow also captures screenshots from the actual application.

### Current verification

[The 0.3.6 ARM workflow](https://github.com/mosestyle/KoboChess/actions/runs/49521519195) passed all 11 CTest cases, launcher/recovery tests, ARM compilation, ELF/dependency checks, QEMU GUI/Stockfish/touch tests and FAT32 packaging checks. The GUI test verifies that Random persists independently of both possible assigned colors and survives reopening the New game dialog and loading the save. Cancelling a changed selection leaves the saved preference intact. The original grayscale framebuffer format and waveform choices are preserved; only automatic flashing is disabled. Physical blink frequency and the unresolved afterimage issue require device verification. No test establishes that ghosting is fixed.


### Verification history

The original 0.3.0 build passed the Linux core suite (1/1), desktop and engine tests (11/11), launcher simulation, ARM dependency checks, QEMU tests and FAT32 packaging checks. The owner confirmed startup on a physical Clara BW after the button-grab correction.

Version 0.3.1 replaces that instruction-level hotfix with a source build. Its tests include independent recovery after supervisor termination, forced termination and suspension, plus a check that **Refresh** preserves the position and move history. See the workflow runs and release notes for the results of the current commit. Initial positive feedback on 0.3.1 was followed by reports of sleep and ghosting. Version 0.3.1 remains a draft. Version 0.3.2 requires physical regression testing.

## Dependencies and licensing

KoboChess is licensed under [GNU GPL version 3 or later](LICENSE). Copyright (C) 2026 mosestyle. Bundled dependencies retain their respective license terms.

The installation archive includes notices and corresponding source for bundled dependencies.

| Dependency | Upstream |
| --- | --- |
| Stockfish 11 | [official-stockfish/Stockfish](https://github.com/official-stockfish/Stockfish/tree/sf_11) |
| QtBase 5.15.19 KDE | [QtBase](https://invent.kde.org/qt/qt/qtbase) |
| Kobo Qt build recipe | [Rain92/kobo-qt-setup-scripts](https://github.com/Rain92/kobo-qt-setup-scripts) |
| Kobo platform plugin | [Rain92/qt6-kobo-platform-plugin](https://github.com/Rain92/qt6-kobo-platform-plugin) |
| FBInk | [NiLuJe/FBInk](https://github.com/NiLuJe/FBInk) |
| ARM toolchain | [KOReader/koxtoolchain](https://github.com/koreader/koxtoolchain) |
| Menu launcher | [NickelMenu](https://github.com/pgaskin/NickelMenu) |

Stockfish, Kobo QPA and FBInk carry GPLv3 licenses. Qt libraries are dynamically linked and can be replaced with compatible builds. GCC runtime libraries, libi2c and DejaVu fonts retain their respective license terms. See `licenses/` in the archive for the complete notices.

KoboChess is an independent project with no affiliation with Rakuten Kobo.
