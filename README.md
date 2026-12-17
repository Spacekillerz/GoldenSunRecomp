# GoldenSunRecomp

*Golden Sun* (GBA, USA/Europe) running natively on Linux, the Steam Deck and
Windows: the game's machine code is statically recompiled into a native program
with [gbarecomp], not emulated.

> **Alpha: experimental and unfinished.** There is no release yet, and the game
> has not been played through.
>
> - It boots and plays its opening, up to walking around the first village.
>   Nothing past that has been properly tested.
> - Expect crashes and bugs, and do not rely on your saves.
> - Code the recompiler has not found yet runs through the built-in interpreter.
>
> Bug reports are welcome: say what you were doing and attach
> `recomp_coverage_AGSE.json`, never your ROM, BIOS or a build of the game.

**No game data is included or distributed.** You supply your own dump of the
cartridge and of the GBA BIOS; the game is compiled from them on your machine.

## Play

### What you need

| File     | Expected dump                                      | SHA-1                                      |
|----------|----------------------------------------------------|--------------------------------------------|
| ROM      | Golden Sun (USA, Europe), `.gba`, not zipped, 8 MB | `5c4695205413df7db52b9a184815a07783999971` |
| GBA BIOS | `gba_bios.bin`, 16 KB                              | `300c20df6731a33952ded8c436f7f186d25d3492` |

Any other revision or region (French, German, Italian, Spanish, Japanese) is
refused: the recompiled code is tied to this exact ROM.

### Install (Linux, Steam Deck)

No release is published yet: until then, [build it yourself](#build-and-run-locally).
The steps below apply once there is one.

Download `GoldenSunRecomp-linux-x86_64-<version>.flatpak` from
[Releases](../../releases) and install it. On a Steam Deck, do this in Desktop
Mode, from Konsole:

```sh
flatpak install --user ./GoldenSunRecomp-linux-x86_64-*.flatpak
```

The first install also fetches the Freedesktop SDK (about 1 GB): it provides the
compiler that builds the game on your machine.

### First launch

1. Put the ROM and the BIOS where they are found automatically. File names do not
   matter, they are recognized by content:
   - `~/Emulation/roms/gba/` and `~/Emulation/bios/` (EmuDeck's layout, also on an
     SD card);
   - or anywhere in `~/Downloads` or your home folder.
2. Launch **Golden Sun Recomp**. Both files show as *Verified*.
3. Press **Build and play**. The game compiles once.

Every later launch starts the game directly.

### Windows

Download `GoldenSunRecomp-windows-x64-<version>.zip` from
[Releases](../../releases) and extract the whole folder anywhere writable: it
carries its own compiler (w64devkit) in `toolchain\`, so nothing needs to be
installed. Run `GoldenSunBuilder.exe`; the program is not code-signed, so
SmartScreen may ask you to confirm (*More info* > *Run anyway*).

The ROM and BIOS are found in `Emulation\roms\gba` and `Emulation\bios` on any
drive (EmuDeck), in Downloads, Documents or Desktop, or picked with *Choose
file*. Builds, saves and states live in `%LOCALAPPDATA%\GoldenSun`.

### Steam Deck

After installing in Desktop Mode, open Steam > Games > *Add a Non-Steam Game to
My Library*, tick **Golden Sun Recomp**, and add it. In Gaming Mode the
first-launch screen works with the controller alone: press A on *Build and play*.

### Controls

GBA buttons follow QWERTY key positions (B is W on an AZERTY keyboard); system
shortcuts follow the printed key.

| Action                  | Keyboard              | Controller   |
|-------------------------|-----------------------|--------------|
| A / B                   | X / Z                 | A / B        |
| L / R                   | C / V                 | LB / RB      |
| Start / Select          | Enter / Right Shift   | Start / Back |
| D-pad                   | Arrow keys            | D-pad        |
| Settings menu           | Escape                | Guide        |
| Fullscreen              | F11                   | R3           |
| Pause                   | P                     | L3           |
| Rewind / fast-forward   | 1 / 2 (held)          | LT / RT      |
| Load / save state       | F1–F9 / Shift + F1–F9 |              |
| Volume up / down        | Page Up / Page Down   |              |
| Window bigger / smaller | Ctrl + Page Up / Down |              |

### Where things live

Everything the app writes stays in
`~/.var/app/io.github.spacekillerz.GoldenSunRecomp/data/GoldenSunRecomp/`:
the compiled game (`src/`), your saves and save states (`saves/`), and the build
log (`build.log`). Your ROM and BIOS are only read, never copied or modified.

- **Update:** install the new release; the next launch recompiles once, usually
  in seconds.
- **Uninstall:** `flatpak uninstall io.github.spacekillerz.GoldenSunRecomp`,
  then delete the folder above to remove saves too.

### Troubleshooting

- **ROM or BIOS not found:** check it is the unzipped USA/Europe `.gba`, and run
  `flatpak run io.github.spacekillerz.GoldenSunRecomp --scan` to see what the
  search finds.
- **Choose file does nothing:** the file dialog is not available inside the
  Flatpak sandbox yet; move the files into one of the folders above.
- **Build fails:** the last lines of `build.log` (path above) say why; attach it
  to an issue.

## Legal

This repository contains no ROM, no BIOS, no decompiled game source and no
recompiled game code: only original recompiler, runtime and build code. You must
use your own legally obtained dumps. Golden Sun is a trademark of Nintendo and
Camelot Software Planning; this is an unaffiliated, non-commercial project.

## Development

### Layout

| Path                  | Role                                                 |
|-----------------------|------------------------------------------------------|
| `gbarecomp/`          | Recompiler + runtime (submodule, upstream mstan)     |
| `recomp-ui/`          | Launcher and in-game menu (submodule)                |
| `game.toml`           | Per-game recompiler config: the file we iterate on   |
| `src/main.cpp`        | Host entry point, runtime options                    |
| `tools/builder/`      | First-run builder app (the released artifact)        |
| `packaging/`          | Flatpak manifest template, icon, release notes       |
| `scripts/`            | bootstrap, regen, build, run, package, verify-inputs |
| `patches/`            | Local gbarecomp patches, applied by bootstrap        |
| `config/config.ini`   | Default hotkeys, seeded next to the executable       |
| `roms/`, `bios/`      | Your own dumps (git-ignored)                         |
| `generated/`          | Recompiled C++ (git-ignored, always regenerated)     |

### Build and run locally

Fedora: `sudo dnf install clang cmake ninja-build SDL2-devel ccache`

```sh
git clone --recurse-submodules https://github.com/Spacekillerz/GoldenSunRecomp
scripts/bootstrap.sh       # once: apply patches, build the gba_recompile tool
scripts/verify-inputs.sh   # check roms/golden_sun.gba and bios/gba_bios.bin
scripts/regen.sh           # recompile BIOS + cartridge into C++
scripts/build.sh           # compile the native executable
scripts/run.sh             # play; writes the coverage report
```

`scripts/package.sh` makes a portable folder of your own build. It embeds code
translated from your ROM: it is for your own use and must never be shared.

### The coverage loop

Code the static analyzer could not find (indirect calls, jump tables, code copied
to RAM) is run by the interpreter when it is reached, then logged:

- `recomp_coverage_AGSE.json`: what ran natively, healed or interpreted;
- `recomp_master_misses_AGSE.toml.frag`: proposed `[[extra_func]]`,
  `[[code_copy]]` and `[[jump_table]]` entries.

Review each proposal against the disassembly and the
[Golden Sun decomp](https://github.com/Coaltergeist/goldensun-decomp), copy the
genuine ones into `game.toml`, then regen, build and run again. Bump
`app_version` in `tools/builder/builder_core.cpp` so players recompile.

### Map-code overlays

Golden Sun keeps 96 map, menu and cutscene code overlays compressed in the
cartridge and unpacks one at a time into EWRAM `0x02008000`. To recompile
them ahead of time:

- `tools/overlays` (`gs_extend_rom`) unpacks every overlay exactly as it ends
  up in RAM and appends it after the cartridge: the *extended image*.
  The three forms the sound mixer patches itself into follow the overlays.
  `game.toml`'s `[program]` and `[identity]` describe that image; the runtime
  only checks the real cartridge (`[rom]`).
- `overlays.toml` declares each overlay, and each routine the game copies into
  its IWRAM heap, at its own unused RAM address. gbarecomp matches native RAM
  code by content at run time, so the overlay actually loaded selects its own
  code. It also seeds, in the cartridge and the overlays, two idioms the
  recompiler does not follow: inline calls through `r12` and switch tables. It
  is generated:

  ```sh
  scripts/regen.sh   # also writes build-tools/golden_sun_extended.gba and overlays.tsv
  python3 scripts/gen_overlay_config.py build-tools/golden_sun_extended.gba \
      build-tools/overlays.tsv <goldensun-decomp>/original_functions.json overlays.toml
  ```

  Only function addresses and modes are taken from the
  [decomp](https://github.com/Coaltergeist/goldensun-decomp)'s index.

The recompiler runs with `--max-functions 1000000`: past its default of 4096,
discovery silently drops functions.

### The builder and releases

A recompiled binary is translated ROM code, so only the builder is released: it
configures with `-DGBAGAME_BUILDER_ONLY=ON`, which needs no ROM.

```sh
cmake -S . -B build-builder -G Ninja -DGBAGAME_BUILDER_ONLY=ON
cmake --build build-builder && build-builder/test_builder_core
scripts/package_flatpak.sh   # flatpak-build/GoldenSunRecomp.flatpak
```

CI builds and tests the builder on every push, on Linux and on Windows with the
toolchain the zip ships. Pushing a `v*` tag builds the Flatpak (Flathub SDK
container) and the Windows zip (`scripts/package_windows.sh`: w64devkit 2.10.0
trimmed to 64-bit C/C++, SDL2 2.32.10, both pinned by SHA-256) and publishes them
with one `SHA256SUMS.txt`; a tag with a `-` (`v0.1.0-beta.1`) is a pre-release.

## License and credits

[PolyForm Noncommercial 1.0.0](LICENSE), like gbarecomp. Built on
[gbarecomp] and [recomp-ui](https://github.com/RetroPortingToolKit/recomp-ui) by
mstan; the builder is adapted from [BoktaiRecomp](https://github.com/Shy/BoktaiRecomp)
by Shy.

[gbarecomp]: https://github.com/mstan/gbarecomp
