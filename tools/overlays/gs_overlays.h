#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// Golden Sun stores its map code compressed in the cartridge and unpacks one
// overlay at a time into EWRAM 0x02008000. The recompiler only sees code that
// exists in the image it is given, so the build appends every overlay, exactly
// as it appears in RAM, after the 8 MiB cartridge: the "extended image".
namespace gs::overlays {

constexpr std::size_t kRomSize = 0x800000;
constexpr std::size_t kSlotSize = 0x8000;
constexpr uint32_t kRunBase = 0x02008000;

// The sound mixer in the IWRAM library rewrites its inner loop with one of
// three instruction sets; each patched library follows the overlay slots.
constexpr std::size_t kRamLibSource = 0x770;
constexpr std::size_t kRamLibSize = 0x1400;
constexpr std::size_t kMixerVariants = 3;
constexpr std::size_t kMixerSlotSize = 0x2000;

// ROM offsets of the 96 compressed overlays, in slot order.
const std::vector<uint32_t>& overlay_offsets();

// Unpacks the overlay stored at `offset` and converts its Thumb BL pairs from
// absolute overlay offsets to PC-relative form, as the game's FixupRamCode
// does after loading. Returns false with `error` set on malformed input.
bool extract(const std::vector<uint8_t>& rom, uint32_t offset,
             std::vector<uint8_t>& code, std::string& error);

// ROM, then one zero-padded kSlotSize slot per overlay, then one
// kMixerSlotSize slot per patched IWRAM library. `sizes`, when given,
// receives each overlay's unpacked length in slot order.
bool build_extended_image(const std::vector<uint8_t>& rom,
                          std::vector<uint8_t>& image, std::string& error,
                          std::vector<std::size_t>* sizes = nullptr);

std::size_t extended_image_size();

}  // namespace gs::overlays
