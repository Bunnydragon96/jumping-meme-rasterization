// hud.hpp - Minimal 2D overlay: a built-in 3x5 bitmap font and rectangles.
// Having the font in code avoids shipping or loading any font file.
#pragma once

#include <string>

#include "render/framebuffer.hpp"

namespace tr::hud {

// Blends a rectangle over the framebuffer (alpha in [0, 1]).
void fillRect(Framebuffer& fb, int x, int y, int w, int h, const Vec3& color, float alpha);

// Draws text using the built-in font. Supported: A-Z, 0-9 and . : - / % + =
// Lowercase letters are drawn as uppercase. `scale` is the pixel size of one
// font cell. Returns the width in pixels.
int drawText(Framebuffer& fb, int x, int y, const std::string& text, int scale, const Vec3& color);

int textWidth(const std::string& text, int scale);

// Blends the whole image towards a color (used for the loop fade).
void fade(Framebuffer& fb, const Vec3& color, float amount);

}  // namespace tr::hud
