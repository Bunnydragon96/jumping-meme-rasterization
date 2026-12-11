// engine.hpp - Glue between the scene and the renderer. Both the windowed
// application and the headless tools (benchmark, export) drive this class.
#pragma once

#include <memory>
#include <vector>

#include "core/profiler.hpp"
#include "core/thread_pool.hpp"
#include "render/framebuffer.hpp"
#include "render/rasterizer.hpp"
#include "scene/scene.hpp"

namespace tr {

struct EngineConfig {
    int width = 540;    // vertical 9:16 image, like the reference video
    int height = 960;
    int threads = 0;    // 0 = use every hardware thread
    int tileSize = 64;
};

class Engine {
public:
    // The animation always runs at 30 frames per second.
    static constexpr int kTargetFps = 30;
    static constexpr float kFrameTime = 1.0f / float(kTargetFps);

    explicit Engine(const EngineConfig& config);

    // Simulates and renders one frame. `dt` is the time to advance; it is
    // ignored while paused. Does not call Profiler::endFrame() so the caller
    // can still account for presenting the image.
    void tick(float dt);

    void restart();

    // Character selection screen: the animation waits at t = 0 while the
    // camera circles the rider. confirmSelection() starts the animation.
    void beginSelection();
    void confirmSelection();
    void cycleCharacter(int delta);
    void setCharacter(int index) { scene_.setCharacter(index); }
    int character() const { return scene_.characterIndex(); }
    bool selecting() const { return selecting_; }
    void stepOneFrame() { pendingStep_ = true; }  // advance one frame while paused
    void setThreads(int threads);
    int threads() const { return pool_->size(); }
    int tileSize() const { return config_.tileSize; }

    const Framebuffer& framebuffer() const { return fb_; }
    Profiler& profiler() { return profiler_; }
    CameraRig& camera() { return camera_; }
    const Scene& scene() const { return scene_; }
    float time() const { return time_; }

    // Runtime switches.
    bool paused = false;
    bool showHud = true;
    bool showHelp = false;
    bool frustumCulling = true;
    DebugView debugView = DebugView::Shaded;
    float timeScale = 1.0f;
    float displayedFps = 0.0f;  // measured by the application, shown in the HUD

private:
    void drawOverlay();
    void drawSelection();

    EngineConfig config_;
    Profiler profiler_;
    std::unique_ptr<ThreadPool> pool_;
    std::unique_ptr<Rasterizer> rasterizer_;
    Scene scene_;
    CameraRig camera_;
    Framebuffer fb_;
    std::vector<DrawCmd> cmds_;
    FrameUniforms uniforms_;
    float time_ = 0.0f;
    bool pendingStep_ = false;
    bool selecting_ = false;
    float selectClock_ = 0.0f;
};

}  // namespace tr
