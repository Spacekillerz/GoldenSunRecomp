#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "gs_overlays.h"

int main(int argc, char** argv) {
    if (argc != 3 && argc != 4) {
        std::fprintf(stderr,
            "usage: gs_extend_rom <golden_sun.gba> <out.gba> [manifest.tsv]\n"
            "Writes the cartridge followed by its decompressed code overlays,\n"
            "the image gba_recompile reads for this game. The manifest lists\n"
            "slot, cartridge offset and unpacked size of each overlay.\n");
        return 2;
    }
    std::ifstream in(argv[1], std::ios::binary);
    if (!in) {
        std::fprintf(stderr, "cannot read %s\n", argv[1]);
        return 1;
    }
    const std::vector<uint8_t> rom((std::istreambuf_iterator<char>(in)),
                                   std::istreambuf_iterator<char>());
    std::vector<uint8_t> image;
    std::vector<std::size_t> sizes;
    std::string error;
    if (!gs::overlays::build_extended_image(rom, image, error, &sizes)) {
        std::fprintf(stderr, "%s: %s\n", argv[1], error.c_str());
        return 1;
    }
    std::ofstream out(argv[2], std::ios::binary | std::ios::trunc);
    out.write(reinterpret_cast<const char*>(image.data()), std::streamsize(image.size()));
    if (!out) {
        std::fprintf(stderr, "cannot write %s\n", argv[2]);
        return 1;
    }
    if (argc == 4) {
        std::FILE* manifest = std::fopen(argv[3], "w");
        if (!manifest) {
            std::fprintf(stderr, "cannot write %s\n", argv[3]);
            return 1;
        }
        const auto& offsets = gs::overlays::overlay_offsets();
        for (std::size_t i = 0; i < sizes.size(); ++i)
            std::fprintf(manifest, "%zu\t0x%06X\t0x%zX\n", i, offsets[i], sizes[i]);
        std::fclose(manifest);
    }
    return 0;
}
