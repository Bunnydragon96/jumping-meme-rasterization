// assets.hpp - Locates the assets folder (the .obj models) on disk.
#pragma once

#include <string>

namespace tr::assets {

// Remembers argv[0] so the folder can be found next to the executable.
void setExecutablePath(const char* argv0);

// Forces a folder (command line option --assets).
void setOverride(const std::string& dir);

// Returns the assets folder, searched in this order:
//   1. --assets DIR      2. environment variable BRINCO_ASSETS
//   3. ./assets          4. assets next to the executable (and one or two levels up)
//   5. <exe>/../share/brinco/assets (installed copy, used by the Docker image)
//   6. the source tree the program was compiled from
// A folder is accepted when it contains a "models" subfolder. Returns an
// empty string when none is found.
std::string directory();

// Human-readable list of every place that was searched (for error messages).
std::string searchedPlaces();

}  // namespace tr::assets
