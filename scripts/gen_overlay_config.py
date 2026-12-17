#!/usr/bin/env python3
"""Generates overlays.toml, the recompiler config for Golden Sun's RAM code.

usage: gen_overlay_config.py EXTENDED_IMAGE MANIFEST DECOMP_FUNCTIONS_JSON OUT

EXTENDED_IMAGE and MANIFEST come from gs_extend_rom. DECOMP_FUNCTIONS_JSON is
original_functions.json from the Golden Sun decomp
(github.com/Coaltergeist/goldensun-decomp); only function addresses and modes
are read from it.

Every overlay executes at EWRAM 0x02008000, but the recompiler keys functions
by address. Each overlay is therefore declared at its own fake runtime base:
gbarecomp matches native RAM fragments by content at run time, so the declared
address only steers discovery. The ARM routines the game copies into its IWRAM
heap, and the three self-patched forms of its sound mixer, get the same
treatment. Rerun after changing the extractor or the seeds.

In the cartridge and the overlays alike, the finder stops at two Thumb idioms,
and whatever follows would be interpreted: inline calls through r12, and the
switch tables placed right after their `mov pc`. Both are seeded here.
"""
import json
import sys

ROM_BASE = 0x08000000
ROM_SIZE = 0x800000
SLOT = 0x8000
RUN_BASE = 0x02008000
OVERLAY_FAKE_BASE = 0x02040000
ROUTINE_FAKE_BASE = 0x02340000
ROUTINE_SLOT = 0x1000
MIXER_FAKE_BASE = 0x02380000
MIXER_SLOT = 0x2000
MIXER_VARIANTS = 3
RAMLIB_SIZE = 0x1400
# ARM labels of the self-patching mixer loop in the IWRAM library (decomp
# ramlib.s .Lf38, .Lf8c, .Lf90, .Lf98), as offsets from 0x03000000.
MIXER_ENTRIES = (0x7C8, 0x81C, 0x820, 0x828)
HEADER_ENTRIES = 6
THUNK = 0x47204C00  # ldr r4, [pc, #0]; bx r4
MOV_LR_PC = 0xE1A0E00F
THUMB_MOV_R12_PC = 0x46FC
THUMB_CODE_END = 0x100000  # the cartridge's code ends below this ROM offset
SWITCH_REACH = 0x2000      # furthest a case sits from its switch

# ARM routines DMA-copied into the IWRAM heap before each call; they never run
# from the cartridge, so nothing reaches them without a seed.
RAM_ROUTINES = [
    ("DecompressLZ1", 0x08001B70), ("Routine8001DC8", 0x08001DC8),
    ("BlitFadeDiv4", 0x08001EA8), ("BlitFadeDiv2", 0x08001EF8),
    ("BlitFadeSub", 0x08001F38), ("BlitFadeAdd", 0x08001FB8),
    ("BlitFadeAltDiv4", 0x0800203C), ("BlitFadeAltDiv2", 0x08002098),
    ("BlitFadeAltSub", 0x080020F4), ("BlitFadeAltAdd", 0x080021C4),
    ("DecompressLZ16", 0x08002298), ("DecompressLZ", 0x08002544),
    ("DecompressLZ2", 0x08002808), ("UploadPalette", 0x08002CF4),
    ("FixupRamCode", 0x08002D5C), ("DrawSprite", 0x08009BB8),
    ("ActorScript", 0x0800A494), ("IconDecompress", 0x08015E10),
]

# Entries reached only through `add pc, ...` computed jumps (decomp sources).
RAM_ROUTINE_ENTRIES = {
    # lz1.s: two unrolled byte-copy blocks, 16 entries 8 bytes apart each.
    "DecompressLZ1": [0x08001C74 + 8 * k for k in range(16)]
                     + [0x08001D24 + 8 * k for k in range(16)],
    # lz2.s: 16 bit-reader handlers of 0x20 bytes at .L2b08.
    "DecompressLZ2": [0x08002B08 + 0x20 * k for k in range(16)],
    # draw_sprite.s: the (r0 & 3) * 5 word entry into .L9bd8, and the
    # halfword offset table at .L9cdc.
    "DrawSprite": [0x08009BD8 + 0x14 * k for k in range(4)]
                  + [0x08009BC0, 0x08009C90, 0x08009C9C, 0x08009CA4,
                     0x08009CAC, 0x08009CFC, 0x08009D00],
}


def u16(b, o):
    return int.from_bytes(b[o:o + 2], "little")


def u32(b, o):
    return int.from_bytes(b[o:o + 4], "little")


def header_and_pointer_entries(code):
    """Offsets of the MapCode header thunks and targets, plus Thumb pointers
    into the overlay that land on a PUSH {..., LR} prologue."""
    found = set()
    if all(u32(code, 8 * i) == THUNK for i in range(HEADER_ENTRIES)):
        for i in range(HEADER_ENTRIES):
            found.add(8 * i)
            target = u32(code, 8 * i + 4)
            if target & 1 and RUN_BASE <= target < RUN_BASE + len(code):
                found.add((target & ~1) - RUN_BASE)
    for off in range(0, len(code) - 3, 4):
        value = u32(code, off)
        if not value & 1 or not RUN_BASE <= value < RUN_BASE + len(code):
            continue
        target = (value & ~1) - RUN_BASE
        if target + 1 < len(code) and u16(code, target) & 0xFF00 == 0xB500:
            found.add(target)
    return found


def is_thumb_bx(op):
    return op & 0xFF87 == 0x4700


def inline_call_returns(code):
    """Offsets after `mov r12, pc; bx rN` (decomp macro .call_via): the RAM
    routine returns there with `add r12, #1; bx r12`."""
    return {off + 4 for off in range(0, len(code) - 5, 4)
            if u16(code, off) == THUMB_MOV_R12_PC and is_thumb_bx(u16(code, off + 2))}


def switch_cases(code, base):
    """Offsets of the cases of every `mov pc, rN` switch. `code` is linked at
    `base`. The table starts at the next word and ends where its first case
    begins, so its size needs no guess."""
    found = set()
    for site in range(0, len(code) - 1, 2):
        if u16(code, site) & 0xFF87 != 0x4687:
            continue
        table = (site + 5) & ~3
        # One switch keeps the table's own address in front of the table.
        if table + 4 <= len(code) and u32(code, table) == base + table + 4:
            table += 4
        cases, pos, end = [], table, len(code)
        while pos + 4 <= end:
            case = u32(code, pos) - base
            if case % 2 or not 0 <= case < len(code) or abs(case - site) > SWITCH_REACH \
                    or table <= case < pos + 4:
                break
            cases.append(case)
            if case > table:
                end = min(end, case)
            pos += 4
        if len(cases) >= 3:
            found.update(cases)
    return found


def decomp_entries(path):
    cartridge, overlays = set(), {}
    for f in json.load(open(path))["functions"]:
        domain = f["domain"]
        if domain == "rom":
            cartridge.add((f["address"], f["mode"]))
        elif domain.startswith("overlay:rom_"):
            offset = int(domain[len("overlay:rom_"):], 16)
            overlays.setdefault(offset, set()).add((f["address"], f["mode"]))
    return cartridge, overlays


def extra_func(lines, addr, mode, name=None):
    lines += ["[[extra_func]]", f"addr = {addr:#010x}", f'mode = "{mode}"']
    if name:
        lines.append(f'name = "{name}"')
    lines.append("")


def main():
    image_path, manifest_path, decomp_path, out_path = sys.argv[1:5]
    image = open(image_path, "rb").read()
    slots = [line.split("\t") for line in open(manifest_path).read().splitlines()]
    cartridge, overlay_decomp = decomp_entries(decomp_path)

    lines = ["# Generated by scripts/gen_overlay_config.py. Do not edit.",
             "# Golden Sun's RAM code, each region at its own fake runtime base.", ""]
    for slot, rom_offset, size in slots:
        slot, rom_offset, size = int(slot), int(rom_offset, 16), int(size, 16)
        start = ROM_SIZE + slot * SLOT
        code = image[start:start + size]
        fake = OVERLAY_FAKE_BASE + slot * SLOT
        lines += ["[[code_copy]]",
                  f"runtime_start = {fake:#010x}",
                  f"source_start = {ROM_BASE + start:#010x}",
                  f"size = {size:#x}",
                  f'name = "overlay_{rom_offset:06x}"', ""]
        modes = {off: "thumb" for off in header_and_pointer_entries(code)
                 | inline_call_returns(code) | switch_cases(code, RUN_BASE)}
        for address, mode in overlay_decomp.get(rom_offset, ()):
            if 0 <= address - RUN_BASE < size:
                modes.setdefault(address - RUN_BASE, mode)
        for off, mode in sorted(modes.items()):
            extra_func(lines, fake + off, mode, f"ovl_{rom_offset:06x}_{RUN_BASE + off:08x}")

    starts = sorted(source for _, source in RAM_ROUTINES)
    for k, (name, source) in enumerate(RAM_ROUTINES):
        later = [s for s in starts if s > source]
        size = min(later[0] - source, ROUTINE_SLOT) if later else ROUTINE_SLOT
        fake = ROUTINE_FAKE_BASE + k * ROUTINE_SLOT
        lines += ["[[code_copy]]",
                  f"runtime_start = {fake:#010x}",
                  f"source_start = {source:#010x}",
                  f"size = {size:#x}",
                  f'name = "ram_{name}"', ""]
        extra_func(lines, fake, "arm", f"ram_{name}")
        entries = set(RAM_ROUTINE_ENTRIES.get(name, ()))
        # `mov lr, pc` before a computed jump: the callee returns 8 bytes on.
        for at in range(source, source + size - 7, 4):
            if u32(image, at - ROM_BASE) == MOV_LR_PC:
                entries.add(at + 8)
        for entry in sorted(entries):
            assert source < entry < source + size, (name, hex(entry))
            extra_func(lines, fake + entry - source, "arm",
                       f"ram_{name}_{entry - source:x}")

    mixer_source = ROM_BASE + ROM_SIZE + len(slots) * SLOT
    for variant in range(MIXER_VARIANTS):
        fake = MIXER_FAKE_BASE + variant * MIXER_SLOT
        lines += ["[[code_copy]]",
                  f"runtime_start = {fake:#010x}",
                  f"source_start = {mixer_source + variant * MIXER_SLOT:#010x}",
                  f"size = {RAMLIB_SIZE:#x}",
                  f'name = "ramlib_mixer_variant_{variant}"', ""]
        for entry in MIXER_ENTRIES:
            extra_func(lines, fake + entry, "arm", f"mixer{variant}_{0x03000000 + entry:08x}")

    cartridge_code = image[:THUMB_CODE_END]
    for off in inline_call_returns(cartridge_code) | switch_cases(cartridge_code, ROM_BASE):
        cartridge.add((ROM_BASE + off, "thumb"))
    for address, mode in sorted(cartridge):
        extra_func(lines, address, mode)

    with open(out_path, "w") as out:
        out.write("\n".join(lines))


main()
