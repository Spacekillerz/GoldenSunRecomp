#!/usr/bin/env bash
# Builds the host tools: the gbarecomp recompiler and the overlay unpacker.
source "$(dirname "$0")/common.sh"

git -C "$ROOT" submodule update --init --recursive
"$ROOT/scripts/apply_patches.sh"

cmake -S "$GBARECOMP" -B "$TOOLS_BUILD" -G "$GENERATOR" -DCMAKE_BUILD_TYPE=Release
cmake --build "$TOOLS_BUILD" --target gba_recompile -j"$(nproc)"

cmake -S "$ROOT" -B "$HOST_TOOLS" -G "$GENERATOR" -DCMAKE_BUILD_TYPE=Release \
    -DGBAGAME_BUILDER_ONLY=ON -DGBAGAME_BUILDER=OFF -DGBAGAME_RECOMP_UI=OFF
cmake --build "$HOST_TOOLS" --target gs_extend_rom -j"$(nproc)"
