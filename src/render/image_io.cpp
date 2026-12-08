#include "render/image_io.hpp"

#include <cstdio>
#include <vector>

namespace tr {

namespace {
void putU16(std::vector<uint8_t>& b, uint16_t v) {
    b.push_back(uint8_t(v & 0xFF));
    b.push_back(uint8_t(v >> 8));
}
void putU32(std::vector<uint8_t>& b, uint32_t v) {
    for (int i = 0; i < 4; ++i) b.push_back(uint8_t((v >> (8 * i)) & 0xFF));
}
}  // namespace

bool saveBmp(const Framebuffer& fb, const std::string& path) {
    const int w = fb.width, h = fb.height;
    const int rowBytes = (w * 3 + 3) & ~3;  // rows are padded to 4 bytes
    const uint32_t dataSize = static_cast<uint32_t>(rowBytes) * h;

    std::vector<uint8_t> out;
    out.reserve(54 + dataSize);
    out.push_back('B');
    out.push_back('M');
    putU32(out, 54 + dataSize);
    putU32(out, 0);
    putU32(out, 54);
    putU32(out, 40);  // BITMAPINFOHEADER
    putU32(out, static_cast<uint32_t>(w));
    putU32(out, static_cast<uint32_t>(h));  // positive height: bottom-up rows
    putU16(out, 1);
    putU16(out, 24);
    putU32(out, 0);
    putU32(out, dataSize);
    putU32(out, 2835);
    putU32(out, 2835);
    putU32(out, 0);
    putU32(out, 0);

    for (int y = h - 1; y >= 0; --y) {
        const uint32_t* row = fb.color.data() + y * w;
        for (int x = 0; x < w; ++x) {
            out.push_back(uint8_t(row[x] & 0xFF));
            out.push_back(uint8_t((row[x] >> 8) & 0xFF));
            out.push_back(uint8_t((row[x] >> 16) & 0xFF));
        }
        for (int p = w * 3; p < rowBytes; ++p) out.push_back(0);
    }

    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return false;
    const bool ok = std::fwrite(out.data(), 1, out.size(), f) == out.size();
    std::fclose(f);
    return ok;
}

}  // namespace tr
