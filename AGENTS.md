# Agent guide

Pocket chord synthesizer firmware for one board, the WT0132P4-A1 (ESP32-P4),
on the AMY synthesizer. Read [architecture](docs/architecture.md) (layers and
module map) and [maintenance](docs/maintenance.md) (build, ownership, hardware
rules) before changing code. This file holds what those don't: how to work
here and what has bitten before.

## Commands

All from the repository root. Firmware commands need an ESP-IDF 6.0.1 shell
(`. $IDF_PATH/export.sh`; in the devcontainer `/opt/esp/idf/export.sh`).

| What | Command |
|---|---|
| Native tests (Debug + Release) and level-calibration check | `python3 tools/check.py` |
| The same plus both firmware images, failing on any warning; prints Flash/DIRAM | `python3 tools/check.py --firmware` |
| Production firmware | `idf.py -B build/p4 build` |
| Flash it | `idf.py -B build/p4 -p /dev/ttyACM0 flash` |
| Hardware tests (builds and flashes the test firmware) | `python3 tools/hil.py` (`--no-flash`, or a test name) |
| Audio-task timing under load (test firmware on the board) | `python3 tools/perf.py` |
| AMY patch on a fresh submodule / check it | `python3 tools/amy_patches.py` / `--check` |

## Rules

- **Layers point downward only.** `domain/` is pure C11: no ESP-IDF, FreeRTOS
  or AMY. `board/` uses the drivers in `components/`, `domain/input` and
  `domain/timing`. In `engine/`, only the audio task includes
  `board/board.h`, for the audio format. `app/` may use everything below it.
  `main/hil/` uses only the ports listed in maintenance.md.
- **No fallbacks or workarounds.** No try-X-else-Y, no NULL or "not
  initialized" guards for cases callers cannot produce, no invented defaults,
  no compatibility shims, no keeping an old API next to a new one. A missing
  peripheral or failed start-up is fatal. Fix the cause where it is.
- **One target.** No `#ifdef` or config for other boards or chips.
- **No duplication.** Before writing a helper, look for one:
  `domain/numeric.h` (clamps, wrap-around stepping), `domain/timing.h`
  (`synth_time_reached`, audio-frame clock, tempo grid), the domain module
  that owns the data. A helper both board and app need goes in `domain/`.
- **Headers expose what callers use.** Declarations for one layer's own files
  go in `board/internal.h`, `engine/internal.h` or `app/internal.h`. A
  function without callers is deleted.
- **Persistent formats:** change a layout only with a version bump, and
  don't migrate old data. Currently `joy_cal/data` version 2.
- **AMY** (`components/amy/amy`) changes only through
  `components/amy/patches` and `tools/amy_patches.py`. The submodule always
  shows as modified because the patch is applied; that is normal, never
  commit its pointer by accident (`git add -A . ':!components/amy/amy'`).
- **Audio path:** no allocation, logging, NVS, I2C or blocking locks in code
  the audio task runs.
- **Budgets:** flash, internal RAM and audio-task timing must not get worse
  without a reason. Compare `check.py --firmware` output (DIRAM as well as
  Flash: struct padding once cost 256 B unnoticed) and `tools/perf.py` with
  main.
- **Tests:** every `domain/` module has a native suite in `tests/native`
  (add vectors there for new logic); a hardware bug gets a scenario in
  `tests/hil`. Test behavior, not source text.

## Working here

- **Line endings are mixed** (some files CRLF, some LF). Keep each file's
  endings. After any scripted edit, `git diff --stat` and
  `git diff --stat --ignore-cr-at-eol` must report the same counts; a
  difference means a whole file flipped (Python text-mode rewrites do this;
  editor-style string replacement doesn't). Restore the unchanged lines'
  endings from HEAD. Don't add normalization.
- Match the surrounding code: naming (`synth_<module>_*` in domain/engine,
  `app_*` in app, `board_*`/`controls_*` in board), comment density, idiom.
- Work in small commits, each with `tools/check.py` passing (and
  `--firmware` when firmware code changed). Never push. Leave the user's
  uncommitted `.devcontainer`/`.vscode` changes alone.
- **The board** is on `/dev/ttyACM0` (USB passed into WSL with usbipd).
  `tools/hil.py` flashes it with the test firmware. If HIL or perf fail with
  "no reply" or garbled JSON, check whether something else holds the port
  (`ps aux | grep monitor`): usually the user's `idf.py monitor`. Ask; don't
  kill it.
- The first HIL test right after a flash has timed out once on `reboot`.
  Rerun with `--no-flash` before investigating.

## Where things are written down

- [docs/architecture.md](docs/architecture.md): the module map. Update it
  when a module is added, moved or changes responsibility.
- [docs/maintenance.md](docs/maintenance.md): build details, ownership and
  hardware rules, HIL ports, AMY notes.
- [docs/followups.md](docs/followups.md): known problems and deferred work.
  Add an entry instead of leaving a TODO in code; delete it when done.
- `README.md` and [docs/chord/features.md](docs/chord/features.md): what
  the device does, for users.

Don't start other notes files; put findings in one of these.
