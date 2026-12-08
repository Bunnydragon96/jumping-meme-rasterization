#include "render/hud.hpp"

#include <cctype>

namespace tr::hud {

namespace {

struct Glyph {
    char ch;
    const char* rows;  // 5 rows of 3 cells, '#' = filled
};

const Glyph kGlyphs[] = {
    {'0', "####.##.##.####"}, {'1', ".#.##..#..#.###"}, {'2', "###..#####..###"}, {'3', "###..####..####"},
    {'4', "#.##.####..#..#"}, {'5', "####..###..####"}, {'6', "####..####.####"}, {'7', "###..#..#..#..#"},
    {'8', "####.#####.####"}, {'9', "####.####..####"}, {'A', "####.#####.##.#"}, {'B', "##.#.###.#.###."},
    {'C', "####..#..#..###"}, {'D', "##.#.##.##.###."}, {'E', "####..####..###"}, {'F', "####..####..#.."},
    {'G', "####..#.##.####"}, {'H', "#.##.#####.##.#"}, {'I', "###.#..#..#.###"}, {'J', "..#..#..##.####"},
    {'K', "#.##.###.#.##.#"}, {'L', "#..#..#..#..###"}, {'M', "#.########.##.#"}, {'N', "##.#.##.##.##.#"},
    {'O', "####.##.##.####"}, {'P', "####.#####..#.."}, {'Q', "####.##.####..#"}, {'R', "####.###.#.##.#"},
    {'S', "####..###..####"}, {'T', "###.#..#..#..#."}, {'U', "#.##.##.##.####"}, {'V', "#.##.##.##.#.#."},
    {'W', "#.##.########.#"}, {'X', "#.##.#.#.#.##.#"}, {'Y', "#.##.#.#..#..#."}, {'Z', "###..#.#.#..###"},
    {'.', ".............#."}, {':', "....#.....#...."}, {'-', "......###......"}, {'/', "..#..#.#.#..#.."},
    {'%', "#.#..#.#.#..#.#"}, {'+', "....#.###.#...."}, {'=', "...###...###..."},
};

const char* findGlyph(char c) {
    c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    for (const Glyph& g : kGlyphs)
        if (g.ch == c) return g.rows;
    return nullptr;
}

}  // namespace

void fillRect(Framebuffer& fb, int x, int y, int w, int h, const Vec3& color, float alpha) {
    int x0 = std::max(0, x), y0 = std::max(0, y);
    int x1 = std::min(fb.width, x + w), y1 = std::min(fb.height, y + h);
    const uint32_t k = static_cast<uint32_t>(saturate(alpha) * 256.0f);
    const uint32_t cr = uint32_t(saturate(color.x) * 255.0f), cg = uint32_t(saturate(color.y) * 255.0f),
                   cb = uint32_t(saturate(color.z) * 255.0f);
    for (int py = y0; py < y1; ++py) {
        uint32_t* row = fb.color.data() + py * fb.width;
        for (int px = x0; px < x1; ++px) {
            const uint32_t dst = row[px];
            uint32_t r = (((dst >> 16) & 0xFF) * (256 - k) + cr * k) >> 8;
            uint32_t g = (((dst >> 8) & 0xFF) * (256 - k) + cg * k) >> 8;
            uint32_t b = ((dst & 0xFF) * (256 - k) + cb * k) >> 8;
            row[px] = 0xFF000000u | (r << 16) | (g << 8) | b;
        }
    }
}

int textWidth(const std::string& text, int scale) { return static_cast<int>(text.size()) * 4 * scale; }

int drawText(Framebuffer& fb, int x, int y, const std::string& text, int scale, const Vec3& color) {
    int cursor = x;
    for (char c : text) {
        const char* rows = findGlyph(c);
        if (rows) {
            for (int i = 0; i < 15 && rows[i]; ++i) {
                if (rows[i] != '#') continue;
                int gx = cursor + (i % 3) * scale, gy = y + (i / 3) * scale;
                fillRect(fb, gx + 1, gy + 1, scale, scale, Vec3(0.0f), 0.6f);  // drop shadow
                fillRect(fb, gx, gy, scale, scale, color, 1.0f);
            }
        }
        cursor += 4 * scale;
    }
    return cursor - x;
}

void fade(Framebuffer& fb, const Vec3& color, float amount) {
    if (amount <= 0.0f) return;
    fillRect(fb, 0, 0, fb.width, fb.height, color, amount);
}

}  // namespace tr::hud
