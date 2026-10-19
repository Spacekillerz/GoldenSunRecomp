#!/usr/bin/env bash
# Regenerates the recompiled C++ for the BIOS and the cartridge.
# Run again after every reviewed change to game.toml or overlays.toml.
source "$(dirname "$0")/common.sh"

"$ROOT/scripts/verify-inputs.sh"

RECOMPILE="$TOOLS_BUILD/gba_recompile"
EXTEND="$HOST_TOOLS/gs_extend_rom"
for tool in "$RECOMPILE" "$EXTEND"; do
    [[ -x "$tool" ]] || { echo "run scripts/bootstrap.sh first" >&2; exit 1; }
done

"$RECOMPILE" --bios "$BIOS" --config "$GBARECOMP/bios/gba_bios.toml" \
    --out "$ROOT/generated_bios"

# The recompiler reads the cartridge with its map-code overlays unpacked after
# it; game.toml's [identity] is that image's hash.
"$EXTEND" "$ROM" "$EXTENDED_ROM" "$OVERLAY_MANIFEST"

# Past the default cap of 4096, discovery silently drops functions.
"$RECOMPILE" --rom "$EXTENDED_ROM" --config "$ROOT/game.toml" \
    --config "$ROOT/overlays.toml" --max-functions 1000000 --out "$ROOT/generated"
