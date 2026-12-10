#include "core/assets.hpp"

#include <cstdlib>
#include <filesystem>
#include <vector>

namespace tr::assets {

namespace fs = std::filesystem;

namespace {

std::string g_exePath, g_override;

std::vector<fs::path> candidates() {
    std::vector<fs::path> list;
    if (!g_override.empty()) list.emplace_back(g_override);
    if (const char* env = std::getenv("BRINCO_ASSETS"); env && *env) list.emplace_back(env);
    list.emplace_back(fs::path("assets"));
    if (!g_exePath.empty()) {
        std::error_code ec;
        fs::path exe = fs::absolute(fs::path(g_exePath), ec);
        if (!ec) {
            fs::path dir = exe.parent_path();
            list.push_back(dir / "assets");
            list.push_back(dir.parent_path() / "assets");
            list.push_back(dir.parent_path().parent_path() / "assets");
            list.push_back(dir.parent_path() / "share" / "brinco" / "assets");
        }
    }
#ifdef BRINCO_SOURCE_ASSETS
    list.emplace_back(BRINCO_SOURCE_ASSETS);
#endif
    return list;
}

}  // namespace

void setExecutablePath(const char* argv0) { g_exePath = argv0 ? argv0 : ""; }

void setOverride(const std::string& dir) { g_override = dir; }

std::string directory() {
    for (const fs::path& p : candidates()) {
        std::error_code ec;
        if (fs::is_directory(p / "models", ec)) return p.string();
    }
    return {};
}

std::string searchedPlaces() {
    std::string text;
    for (const fs::path& p : candidates()) text += "  " + p.string() + "\n";
    return text;
}

}  // namespace tr::assets
