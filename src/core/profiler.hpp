// profiler.hpp - Per-stage frame timing used for the performance profile.
#pragma once

#include <array>
#include <chrono>
#include <cstdint>
#include <string>

namespace tr {

enum class Stage : int {
    Update = 0,   // animation timeline + particle simulation
    Build,        // draw list construction (character IK, instances)
    Geometry,     // vertex transform, culling, clipping, triangle setup
    Binning,      // assigning triangles to screen tiles
    Raster,       // tile rasterization + per-pixel shading + sky
    Particles,    // billboard particles
    Overlay,      // fades, HUD
    Present,      // copy to the window (only in windowed mode)
    Count
};

const char* stageName(Stage s);

struct FrameCounters {
    uint32_t drawCalls = 0;       // draw commands submitted
    uint32_t drawCallsCulled = 0; // rejected by frustum culling
    uint32_t trianglesIn = 0;     // triangles in non-culled meshes
    uint32_t trianglesOut = 0;    // triangles that reached the rasterizer
    uint32_t particles = 0;
};

class Profiler {
public:
    static constexpr int kStages = static_cast<int>(Stage::Count);

    void beginFrame();
    void add(Stage s, double ms) { current_[static_cast<int>(s)] += ms; }
    void endFrame();
    void reset();

    FrameCounters counters;  // written by the renderer every frame

    // Exponentially smoothed values, good for an on-screen display.
    double smoothedMs(Stage s) const { return smoothed_[static_cast<int>(s)]; }
    double smoothedFrameMs() const { return smoothedFrame_; }

    // Accumulated statistics since the last reset().
    uint64_t frames() const { return frames_; }
    double meanMs(Stage s) const { return frames_ ? total_[static_cast<int>(s)] / frames_ : 0.0; }
    double meanFrameMs() const { return frames_ ? totalFrame_ / frames_ : 0.0; }
    double minFrameMs() const { return frames_ ? minFrame_ : 0.0; }
    double maxFrameMs() const { return maxFrame_; }
    double meanTrianglesIn() const { return frames_ ? double(trisIn_) / frames_ : 0.0; }
    double meanTrianglesOut() const { return frames_ ? double(trisOut_) / frames_ : 0.0; }

    // Human readable table (Spanish) with the mean cost of each stage.
    std::string report(int threads) const;

private:
    std::array<double, kStages> current_{};
    std::array<double, kStages> smoothed_{};
    std::array<double, kStages> total_{};
    double smoothedFrame_ = 0.0, totalFrame_ = 0.0, minFrame_ = 1e30, maxFrame_ = 0.0;
    uint64_t frames_ = 0, trisIn_ = 0, trisOut_ = 0;
};

// Measures the lifetime of a scope and adds it to a profiler stage.
class ScopedTimer {
public:
    ScopedTimer(Profiler& p, Stage s) : prof_(p), stage_(s), start_(std::chrono::steady_clock::now()) {}
    ~ScopedTimer() {
        auto end = std::chrono::steady_clock::now();
        prof_.add(stage_, std::chrono::duration<double, std::milli>(end - start_).count());
    }

private:
    Profiler& prof_;
    Stage stage_;
    std::chrono::steady_clock::time_point start_;
};

}  // namespace tr
