// image_io.hpp - Saves a framebuffer as an uncompressed 24-bit BMP image.
// BMP needs no library and opens natively on both Windows and macOS.
#pragma once

#include <string>

#include "render/framebuffer.hpp"

namespace tr {

bool saveBmp(const Framebuffer& fb, const std::string& path);

}  // namespace tr
