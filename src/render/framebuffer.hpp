// framebuffer.hpp - Color and depth targets the software rasterizer draws into.
#pragma once

#include <cstdint>
#include <vector>

#include "core/math.hpp"

namespace tr {

struct Framebuffer {
    int width = 0, height = 0;
    std::vector<uint32_t> color;  // 0xAARRGGBB, one value per pixel
    std::vector<float> depth;     // NDC depth in [-1, 1]; 1 means "nothing drawn"

    Framebuffer() = default;
    Framebuffer(int w, int h) { resize(w, h); }

    void resize(int w, int h) {
        width = w;
        height = h;
        color.assign(static_cast<size_t>(w) * h, 0xFF000000u);
        depth.assign(static_cast<size_t>(w) * h, 1.0f);
    }
};

inline uint32_t packColor(const Vec3& c) {
    int r = static_cast<int>(saturate(c.x) * 255.0f + 0.5f);
    int g = static_cast<int>(saturate(c.y) * 255.0f + 0.5f);
    int b = static_cast<int>(saturate(c.z) * 255.0f + 0.5f);
    return 0xFF000000u | (uint32_t(r) << 16) | (uint32_t(g) << 8) | uint32_t(b);
}

}  // namespace tr
