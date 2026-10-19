**This download contains no game data.** It is a builder that turns your own
legally dumped *Golden Sun* (USA, Europe) ROM and GBA BIOS into a native game, on
your machine, on first launch.

### Install (Linux desktop or Steam Deck in Desktop Mode)

```sh
flatpak install --user ./GoldenSunRecomp-linux-x86_64-*.flatpak
```

The first install also fetches the Freedesktop SDK (about 1 GB), which provides
the compiler.

### First launch

1. Put your ROM (`.gba`, not zipped) and `gba_bios.bin` in `~/Emulation/roms/gba/`
   and `~/Emulation/bios/` (EmuDeck's layout, SD card included), or anywhere in
   `~/Downloads` or your home folder. File names do not matter: they are found by
   their SHA-1.
2. Launch **Golden Sun Recomp**. Both files show as *Verified*.
3. Press **Build and play**. The game compiles once; every later launch starts
   the game directly.

On a Steam Deck, add it to Steam (Games > Add a Non-Steam Game) to play from
Gaming Mode with the controller.

### Windows

Download `GoldenSunRecomp-windows-x64-*.zip`, extract the whole folder (it
carries its own compiler in `toolchain\`), and run `GoldenSunBuilder.exe`. The
program is not code-signed: if SmartScreen warns, choose *More info* then *Run
anyway*. The ROM and BIOS are searched in `Emulation\roms\gba` and
`Emulation\bios` (EmuDeck), Downloads, Documents and Desktop, or picked with
*Choose file*. The first build takes a few minutes.

| File               | SHA-1                                      |
|--------------------|--------------------------------------------|
| ROM (USA, Europe)  | `5c4695205413df7db52b9a184815a07783999971` |
| GBA BIOS           | `300c20df6731a33952ded8c436f7f186d25d3492` |

`SHA256SUMS.txt` lists the hash of the download.
