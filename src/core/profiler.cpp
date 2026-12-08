#include "core/profiler.hpp"

#include <algorithm>
#include <cstdio>

namespace tr {

const char* stageName(Stage s) {
    switch (s) {
        case Stage::Update: return "Actualizacion";
        case Stage::Build: return "Lista de dibujo";
        case Stage::Geometry: return "Geometria";
        case Stage::Binning: return "Binning";
        case Stage::Raster: return "Rasterizado";
        case Stage::Particles: return "Particulas";
        case Stage::Overlay: return "HUD/efectos";
        case Stage::Present: return "Presentacion";
        default: return "?";
    }
}

void Profiler::beginFrame() { current_.fill(0.0); }

void Profiler::endFrame() {
    double frame = 0.0;
    const double k = 0.08;  // smoothing factor
    for (int i = 0; i < kStages; ++i) {
        frame += current_[i];
        total_[i] += current_[i];
        smoothed_[i] = frames_ == 0 ? current_[i] : smoothed_[i] + (current_[i] - smoothed_[i]) * k;
    }
    smoothedFrame_ = frames_ == 0 ? frame : smoothedFrame_ + (frame - smoothedFrame_) * k;
    totalFrame_ += frame;
    minFrame_ = std::min(minFrame_, frame);
    maxFrame_ = std::max(maxFrame_, frame);
    trisIn_ += counters.trianglesIn;
    trisOut_ += counters.trianglesOut;
    ++frames_;
}

void Profiler::reset() {
    smoothed_.fill(0.0);
    total_.fill(0.0);
    smoothedFrame_ = totalFrame_ = maxFrame_ = 0.0;
    minFrame_ = 1e30;
    frames_ = trisIn_ = trisOut_ = 0;
}

std::string Profiler::report(int threads) const {
    std::string out;
    char line[256];
    std::snprintf(line, sizeof(line),
                  "Perfil de rendimiento: %llu cuadros, %d hilo(s)\n"
                  "  %-16s %10s %8s\n",
                  static_cast<unsigned long long>(frames_), threads, "Etapa", "ms/cuadro", "%");
    out += line;
    double mean = meanFrameMs();
    for (int i = 0; i < kStages; ++i) {
        double ms = meanMs(static_cast<Stage>(i));
        if (ms <= 0.0) continue;
        std::snprintf(line, sizeof(line), "  %-16s %10.3f %7.1f%%\n", stageName(static_cast<Stage>(i)), ms,
                      mean > 0.0 ? 100.0 * ms / mean : 0.0);
        out += line;
    }
    std::snprintf(line, sizeof(line),
                  "  %-16s %10.3f  (min %.3f, max %.3f)\n"
                  "  Capacidad: %.1f cuadros/s sin limite | Triangulos: %.0f enviados, %.0f rasterizados\n",
                  "TOTAL", mean, minFrameMs(), maxFrameMs(), mean > 0.0 ? 1000.0 / mean : 0.0,
                  meanTrianglesIn(), meanTrianglesOut());
    out += line;
    return out;
}

}  // namespace tr
