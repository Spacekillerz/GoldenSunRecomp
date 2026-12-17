#include "gs_overlays.h"

#include <algorithm>
#include <cstdio>

namespace gs::overlays {

namespace {

// Map, menu and cutscene overlays, named in the decomp's linker scripts after
// their cartridge offset (linker/overlays/rom_XXXXXX.ld).
const std::vector<uint32_t> kOffsets = {
    0x779188, 0x7795E8, 0x77A7C8, 0x77DD1C, 0x780898, 0x784360, 0x78603C, 0x786F0C,
    0x787E04, 0x7892C8, 0x78AC38, 0x78B2AC, 0x78C76C, 0x78DC80, 0x78DD40, 0x78DE18,
    0x78DEE8, 0x78EF88, 0x791794, 0x793768, 0x794AC0, 0x797740, 0x797990, 0x7987AC,
    0x798DC4, 0x799998, 0x799ABC, 0x79AAD8, 0x79B154, 0x79C0C4, 0x79C738, 0x79DD90,
    0x79E5C0, 0x7A0010, 0x7A04AC, 0x7A1FF0, 0x7A2BF0, 0x7A37F0, 0x7A4370, 0x7A5214,
    0x7A67D8, 0x7A6AE4, 0x7A7298, 0x7A8C8C, 0x7AA430, 0x7AC2D8, 0x7B0400, 0x7B2078,
    0x7B4558, 0x7B6668, 0x7B7790, 0x7B7F1C, 0x7B8CB0, 0x7B9CB4, 0x7BC690, 0x7BDEB0,
    0x7BF5A8, 0x7C097C, 0x7C3044, 0x7C37AC, 0x7C460C, 0x7C5974, 0x7C5EFC, 0x7C6BAC,
    0x7C7B9C, 0x7CA63C, 0x7CB2C0, 0x7CED6C, 0x7D0E88, 0x7D30E0, 0x7D4AF4, 0x7D5838,
    0x7D6418, 0x7D768C, 0x7D95DC, 0x7DB0C8, 0x7DDB88, 0x7E0928, 0x7E3E08, 0x7E636C,
    0x7E7574, 0x7EAF28, 0x7EBDFC, 0x7EC19C, 0x7EC968, 0x7ED0A0, 0x7EF4F4, 0x7F148C,
    0x7F21B8, 0x7F2F14, 0x7F6E64, 0x7FA4EC, 0x7FB4A8, 0x7FC618, 0x7FC720, 0x7FCD20,
};

struct Input {
    const std::vector<uint8_t>& rom;
    std::size_t pos;
    bool overrun = false;

    uint8_t byte() {
        if (pos >= rom.size()) {
            overrun = true;
            return 0;
        }
        return rom[pos++];
    }
};

class Output {
public:
    explicit Output(std::vector<uint8_t>& out) : out_(out) {}

    bool literal(uint8_t b) {
        if (out_.size() >= kSlotSize) return false;
        out_.push_back(b);
        return true;
    }

    bool copy(std::size_t distance, std::size_t length) {
        if (distance == 0 || distance > out_.size() ||
            out_.size() + length > kSlotSize) return false;
        const std::size_t start = out_.size() - distance;
        for (std::size_t i = 0; i < length; ++i) out_.push_back(out_[start + i]);
        return true;
    }

    std::size_t size() const { return out_.size(); }

private:
    std::vector<uint8_t>& out_;
};

// Mode 0: an LSB-first bit stream. A set flag bit is a literal byte; otherwise
// a unary-coded length selects a back reference with a short or long distance.
bool unpack_bitstream(Input& in, Output& out, std::string& error) {
    uint32_t acc = 0;
    unsigned count = 0;
    auto bits = [&](unsigned n) {
        while (count < n) {
            acc |= uint32_t(in.byte()) << count;
            count += 8;
        }
        const uint32_t value = acc & ((1u << n) - 1u);
        acc >>= n;
        count -= n;
        return value;
    };
    auto back_reference = [&](std::size_t length) {
        std::size_t distance;
        if (bits(1)) {
            distance = 1 + bits(5);
        } else {
            if (out.size() <= 33) return false;
            unsigned width = 0;
            for (std::size_t window = out.size() - 33; window; window >>= 1) ++width;
            distance = 33 + bits(width < 12 ? width : 12);
        }
        return out.copy(distance, length);
    };

    while (!in.overrun) {
        if (bits(1)) {
            if (!out.literal(uint8_t(bits(8)))) break;
            continue;
        }
        std::size_t length = 2;
        while (length < 6 && bits(1)) ++length;
        if (length == 6) {
            if (bits(1)) {
                length = bits(2);
                if (length) {
                    length += 7;
                } else {
                    length = bits(7);
                    if (!length) return true;
                    length += 10;
                }
            } else {
                length = bits(1) ? 7 : 6;
            }
        }
        if (!back_reference(length)) break;
    }
    error = in.overrun ? "compressed stream runs past the cartridge"
                       : "invalid back reference";
    return false;
}

// Mode 1: one flag byte (MSB first) per eight items; a set flag is a two-byte
// back reference (4-bit length, 12-bit distance), `00 00` ends the stream.
bool unpack_flagged(Input& in, Output& out, std::string& error) {
    uint8_t flags = 0;
    unsigned remaining = 0;
    while (!in.overrun) {
        if (remaining == 0) {
            flags = in.byte();
            remaining = 8;
        }
        const bool reference = flags & 0x80u;
        flags = uint8_t(flags << 1);
        --remaining;
        if (!reference) {
            if (!out.literal(in.byte())) break;
            continue;
        }
        const uint8_t lo = in.byte();
        const uint8_t hi = in.byte();
        if (lo == 0 && hi == 0) return true;
        const std::size_t distance = (std::size_t(lo & 0xF0u) << 4) | hi;
        std::size_t length = lo & 0x0Fu;
        if (length == 0) length = 16 + in.byte();
        if (!out.copy(distance, length + 1)) break;
    }
    error = in.overrun ? "compressed stream runs past the cartridge"
                       : "invalid back reference";
    return false;
}

uint16_t read16(const std::vector<uint8_t>& b, std::size_t at) {
    return uint16_t(b[at] | (b[at + 1] << 8));
}

void write16(std::vector<uint8_t>& b, std::size_t at, uint32_t v) {
    b[at] = uint8_t(v);
    b[at + 1] = uint8_t(v >> 8);
}

// The stored BL pairs hold the target's offset within the overlay; the CPU
// needs it relative to the second halfword's offset.
void relocate_thumb_calls(std::vector<uint8_t>& code) {
    for (std::size_t pc = 2; pc + 1 < code.size(); pc += 2) {
        const uint16_t first = read16(code, pc - 2);
        const uint16_t second = read16(code, pc);
        if ((first & 0xF800u) != 0xF000u || (second & 0xF800u) != 0xF800u) continue;
        const uint32_t target = (uint32_t(first & 0x7FFu) << 12) | (uint32_t(second & 0x7FFu) << 1);
        const uint32_t rel = (target - uint32_t(pc)) & 0x7FFFFFu;
        write16(code, pc - 2, (rel >> 12) | 0xF000u);
        write16(code, pc, ((rel >> 1) & 0x7FFu) | 0xF800u);
    }
}

// The mixer loop (library offset 0x828) is four 9-word groups; the game fills
// words 0, 1, 3, 4, 5 and 6 of each group from a 6-word table entry at 0x8D4
// plus 0, 0x18 or 0x30 (decomp ramlib.s, .Lf38 to .Lf98).
void patch_mixer_loop(std::vector<uint8_t>& lib, std::size_t variant) {
    constexpr std::size_t kTable = 0x8D4, kEntry = 0x18, kLoop = 0x828, kGroup = 0x24;
    constexpr std::size_t kSlots[6] = {0, 4, 12, 16, 20, 24};
    const std::vector<uint8_t> original = lib;
    for (std::size_t group = 0; group < 4; ++group) {
        for (std::size_t word = 0; word < 6; ++word) {
            const std::size_t from = kTable + variant * kEntry + word * 4;
            const std::size_t to = kLoop + group * kGroup + kSlots[word];
            std::copy(original.begin() + from, original.begin() + from + 4, lib.begin() + to);
        }
    }
}

}  // namespace

const std::vector<uint32_t>& overlay_offsets() { return kOffsets; }

std::size_t extended_image_size() {
    return kRomSize + kOffsets.size() * kSlotSize + kMixerVariants * kMixerSlotSize;
}

bool extract(const std::vector<uint8_t>& rom, uint32_t offset,
             std::vector<uint8_t>& code, std::string& error) {
    code.clear();
    if (offset >= rom.size()) {
        error = "overlay offset outside the cartridge";
        return false;
    }
    Input in{rom, offset};
    Output out(code);
    const uint8_t mode = in.byte();
    bool ok;
    if (mode == 0) {
        ok = unpack_bitstream(in, out, error);
    } else if (mode == 1) {
        ok = unpack_flagged(in, out, error);
    } else {
        error = "unknown compression mode " + std::to_string(mode);
        return false;
    }
    if (!ok) return false;
    relocate_thumb_calls(code);
    return true;
}

bool build_extended_image(const std::vector<uint8_t>& rom,
                          std::vector<uint8_t>& image, std::string& error,
                          std::vector<std::size_t>* sizes) {
    if (rom.size() != kRomSize) {
        error = "cartridge is not 8 MiB";
        return false;
    }
    if (sizes) sizes->clear();
    image.assign(extended_image_size(), 0);
    std::copy(rom.begin(), rom.end(), image.begin());
    std::vector<uint8_t> code;
    for (std::size_t i = 0; i < kOffsets.size(); ++i) {
        if (!extract(rom, kOffsets[i], code, error)) {
            char where[64];
            std::snprintf(where, sizeof(where), "overlay at 0x%06X: ", kOffsets[i]);
            error = where + error;
            return false;
        }
        std::copy(code.begin(), code.end(), image.begin() + kRomSize + i * kSlotSize);
        if (sizes) sizes->push_back(code.size());
    }
    const std::size_t mixer_base = kRomSize + kOffsets.size() * kSlotSize;
    for (std::size_t v = 0; v < kMixerVariants; ++v) {
        std::vector<uint8_t> lib(rom.begin() + kRamLibSource,
                                 rom.begin() + kRamLibSource + kRamLibSize);
        patch_mixer_loop(lib, v);
        std::copy(lib.begin(), lib.end(), image.begin() + mixer_base + v * kMixerSlotSize);
    }
    return true;
}

}  // namespace gs::overlays
