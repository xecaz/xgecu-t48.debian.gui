# xgecu-gui

A Debian/Linux GUI for the XGecu **T48 / T56 / TL866II+** universal device programmers, built on top of the open-source [minipro](https://gitlab.com/DavidGriffith/minipro) CLI/library. Aims to give Linux users a Qt6 desktop experience comparable to the proprietary Windows **Xgpro** application — using the same hardware, no Wine required.

License: **GPL-3.0-or-later** (inherited from linking minipro).

![Screenshot — writing an AT27C256 EPROM](screenshot.jpg)

**User guide:** [`docs/USAGE.md`](docs/USAGE.md) — step-by-step walkthrough of the GUI, including udev setup, ZIF placement, every device action, hex-editor power tools, and a troubleshooting section.

## Status

Current release: **v0.6.0**. Verified on a real T48 against a Microchip-fab AT27C256 (UV-EPROM) and an ATmega328P (incl. a live fuse-write round-trip).

**Device operations**
- ✅ Programmer auto-detect (T48 / T56 / TL866II+)
- ✅ Chip selection: ~37k entries from the Windows DB, **filterable by category** (ROM/MCU/PLD/SRAM/NAND/eMMC/VGA); chips minipro can't program (incl. NAND/eMMC/VGA-EDID) are shown grayed out with a "Windows-only" tag
- ✅ **Programmer-aware ZIF placement preview** — socket size + chip orientation follow the detected model (T48 48-pin top/notch-up, T56 56-pin, TL866II+ 40-pin bottom)
- ✅ **Read**, **Verify**, **Blank check**, **Detect chip ID** (with reverse-lookup of mismatches)
- ✅ **Erase** (gated on `can_erase`; pre-erase blank-probe to refuse empty sockets)
- ✅ **Write** (size-strict, pre-write blank-probe, optional auto-verify) — the dialog shows the programming voltages (VPP / VDD / VCC / pulse) minipro will apply
- ✅ **Fuse / config + lock-bit editor** for MCUs (AVR/PIC), mask-aware, read/write/verify with a separate, warned lock-bit write
- ✅ Code + Data (EEPROM) tabs for chips with separate areas (AVR/PIC), each with its own buffer/undo/dirty state

**Buffer & file tools**
- ✅ Editable hex view: cursor, selection, undo/redo, red highlight on unsaved edits, **Fill**, **Copy range**, **Move range**, **Find** (hex/ASCII/decimal), **Go to**, **Copy address** (Ctrl+Shift+C)
- ✅ **Intel HEX / Motorola S-record / raw binary** load + save (auto-detected on open)
- ✅ **Open at offset** — merge files into a larger buffer (rebase or honor absolute addresses)
- ✅ **Split / Combine** — de-interleave to two files or interleave/concatenate back (8/16-bit EPROM sets)
- ✅ **Auto serial-number production mode** — incrementing/date/random serial patched per Write, advanced + logged, with a **hex preview** showing the serial highlighted in the buffer

**Production & UI**
- ✅ **Mass-production mode** — program a run of chips, re-prompting between burns, with a target count, optional per-chip serial advance, and an auto-verify toggle (a failed verify stops the run)
- ✅ **Preferences**: Light / Dark / Hacker / Amber themes + independent UI & hex-editor font sizes (persisted)
- ✅ `.deb` packaging (udev rules, `.desktop`, icon)

Not yet (need those chip types in hand to validate):
- Per-bit fuse decode (named CKDIV8 / SPIEN / … checkboxes)
- Logic IC test, SRAM test, JEDEC PLD programming, ICSP + per-chip voltage / SPI-clock override (all minipro-capable, just unwired)
- NAND / eMMC / VGA-EDID *programming* — blocked upstream in minipro (no protocol code)

## Build (Debian 13)

```bash
sudo apt install build-essential cmake ninja-build pkg-config git \
    qt6-base-dev qt6-tools-dev qt6-base-dev-tools \
    libusb-1.0-0-dev zlib1g-dev python3-venv python3-lxml

# Clone with the minipro submodule:
git clone --recurse-submodules https://github.com/xecaz/xgecu-t48.debian.gui.git xgecu-gui
cd xgecu-gui
# If you already cloned without --recurse-submodules:
# git submodule update --init --recursive

# Python venv for the chip-DB merge script:
python3 -m venv .venv
.venv/bin/pip install -r scripts/requirements.txt

cmake -S . -B build -G Ninja
cmake --build build
./build/xgecu-gui
```

USB access: install minipro's udev rules so the device is accessible without
root.

```bash
sudo cp third_party/minipro/udev/60-minipro.rules /etc/udev/rules.d/
sudo cp third_party/minipro/udev/61-minipro-uaccess.rules /etc/udev/rules.d/
sudo udevadm control --reload && sudo udevadm trigger
# Then unplug and replug the programmer.
```

## Layout

- `src/core/` — non-GUI logic: `Programmer` + `ProgrammerWorker` (dedicated `QThread`), `ChipDatabase`, `BufferModel` (dirty tracking), `FileFormat` (HEX/S-record/binary + split/combine), `SerializationConfig` (serial numbers).
- `src/ui/` — Qt widgets: `MainWindow`, `ChipSelectDialog`, `ZifSocketView`, `HexView`, `FuseEditorWidget`, `PreferencesDialog`, `SerializationDialog`, and `Theme`/`ThemeManager`.
- `scripts/merge_chip_lists.py` — merges minipro's `infoic.xml` with the Windows `T48_List.txt` into `data/chips_merged.json`.
- `data/chips_merged.json` — generated chip catalog, embedded via Qt resources at build time.
- `third_party/minipro/` — git submodule of upstream [minipro](https://gitlab.com/DavidGriffith/minipro). Built by CMake (via its own Makefile) into `libminipro.a` and linked statically; its HEX/S-record parsers are reused for file I/O.
- `tests/` — Qt Test unit tests: chip DB, buffer model, file formats (HEX/S-record round-trips, split/combine, serial render), plus a gated live-hardware harness.

See [`CLAUDE.md`](CLAUDE.md) for the architecture/design notes.

## Credits

Created by **Xecaz** with a healthy dose of **Claude Code** in 2026.
