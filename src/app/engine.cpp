#include "app/engine.hpp"

#include <cstdio>

#include "render/hud.hpp"
#include "render/particle_renderer.hpp"

namespace tr {

Engine::Engine(const EngineConfig& config) : config_(config), fb_(config.width, config.height) {
    setThreads(config.threads);
}

void Engine::setThreads(int threads) {
    int maxThreads = ThreadPool::hardwareThreads();
    if (threads <= 0) threads = maxThreads;
    threads = std::max(1, std::min(threads, 64));
    rasterizer_.reset();
    pool_ = std::make_unique<ThreadPool>(threads);
    rasterizer_ = std::make_unique<Rasterizer>(*pool_, profiler_, config_.tileSize);
}

void Engine::restart() {
    time_ = 0.0f;
    scene_.reset();
}

void Engine::beginSelection() {
    restart();
    paused = false;
    selecting_ = true;
    selectClock_ = 0.0f;
    camera_.resetUser();
}

void Engine::confirmSelection() {
    selecting_ = false;
    scene_.characterClock = 0.0f;
    camera_.resetUser();
    restart();
}

void Engine::cycleCharacter(int delta) {
    const int n = int(characterRoster().size());
    scene_.setCharacter(((scene_.characterIndex() + delta) % n + n) % n);
}

void Engine::tick(float dt) {
    profiler_.beginFrame();
    if (selecting_) {
        // Turntable: time stays at 0, the rider idles and the camera circles it.
        ScopedTimer timer(profiler_, Stage::Update);
        selectClock_ += dt;
        scene_.characterClock = selectClock_;
        scene_.update(0.0f);
        camera_.orbit(30.0f * dt, 0.0f);
    } else {
        ScopedTimer timer(profiler_, Stage::Update);
        if (!paused || pendingStep_) {
            time_ += pendingStep_ ? kFrameTime : dt * timeScale;
            pendingStep_ = false;
            if (time_ >= timeline::kDuration) restart();  // loop
        }
        scene_.update(time_);
        if (!paused) camera_.relax(dt);
    }
    {
        ScopedTimer timer(profiler_, Stage::Build);
        uniforms_.debugView = debugView;
        uniforms_.frustumCulling = frustumCulling;
        scene_.build(cmds_, uniforms_, camera_, fb_.width, fb_.height);
    }
    rasterizer_->render(cmds_, uniforms_, fb_);
    {
        ScopedTimer timer(profiler_, Stage::Particles);
        const auto& particles = scene_.particles().particles();
        profiler_.counters.particles = static_cast<uint32_t>(particles.size());
        drawParticles(particles, uniforms_, fb_, *pool_);
    }
    {
        ScopedTimer timer(profiler_, Stage::Overlay);
        if (selecting_) {
            drawSelection();
        } else {
            hud::fade(fb_, Vec3(1.0f), timeline::loopFade(time_));
            drawOverlay();
        }
    }
}

void Engine::drawSelection() {
    const Vec3 white{1, 1, 1}, yellow{1.0f, 0.86f, 0.3f};
    const int W = fb_.width, H = fb_.height;
    auto centered = [&](int y, const std::string& text, int size, const Vec3& color) {
        hud::drawText(fb_, (W - hud::textWidth(text, size)) / 2, y, text, size, color);
    };

    hud::fillRect(fb_, 0, 40, W, 70, Vec3(0.0f), 0.45f);
    centered(52, "ELIGE TU PERSONAJE", 4, yellow);
    centered(84, "BRINCO - COMP 4046", 2, white);

    const auto& roster = characterRoster();
    const CharacterSpec& spec = roster[size_t(scene_.characterIndex())];
    const int boxY = H - 250;
    hud::fillRect(fb_, 30, boxY, W - 60, 190, Vec3(0.0f), 0.5f);
    const std::string name = "- " + spec.name + " -";
    centered(boxY + 18, name, 7, yellow);
    centered(boxY + 70, spec.description, 3, white);

    // One marker per rider; the selected one is filled.
    const int dot = 14, gap = 12, total = int(roster.size()) * (dot + gap) - gap;
    for (size_t i = 0; i < roster.size(); ++i) {
        int x = (W - total) / 2 + int(i) * (dot + gap);
        bool on = int(i) == scene_.characterIndex();
        hud::fillRect(fb_, x, boxY + 104, dot, dot, on ? yellow : white, on ? 1.0f : 0.35f);
    }
    centered(boxY + 134, "FLECHAS IZQ / DER: CAMBIAR", 2, white);
    centered(boxY + 152, "ENTER O ESPACIO: COMENZAR", 2, yellow);
}

void Engine::drawOverlay() {
    const Vec3 white{1, 1, 1}, yellow{1.0f, 0.86f, 0.3f}, cyan{0.5f, 0.95f, 1.0f};
    char text[160];
    const int W = fb_.width, H = fb_.height;

    if (paused) {
        const char* label = "PAUSA";
        int w = hud::textWidth(label, 6);
        hud::fillRect(fb_, (W - w) / 2 - 14, 150, w + 22, 50, Vec3(0.0f), 0.45f);
        hud::drawText(fb_, (W - w) / 2, 160, label, 6, yellow);
        const char* hint = "FLECHAS: ORBITAR   Z/X: ZOOM   C: CENTRAR";
        hud::drawText(fb_, (W - hud::textWidth(hint, 2)) / 2, 208, hint, 2, white);
        const char* hint2 = "ESPACIO: CONTINUAR   N: CUADRO SIGUIENTE";
        hud::drawText(fb_, (W - hud::textWidth(hint2, 2)) / 2, 224, hint2, 2, white);
    }

    if (showHelp) {
        const char* lines[] = {"CONTROLES",
                               "ESPACIO     PAUSAR / CONTINUAR",
                               "FLECHAS     ORBITAR CAMARA EN PAUSA",
                               "A D W S     ORBITAR CAMARA EN PAUSA",
                               "Z / X       ACERCAR / ALEJAR",
                               "C           CENTRAR CAMARA",
                               "N           AVANZAR UN CUADRO",
                               "R           REINICIAR ANIMACION",
                               "E           ELEGIR OTRO PERSONAJE",
                               "- / =       VELOCIDAD DE REPRODUCCION",
                               "1 2 3 4     VISTA: FINAL NORMALES Z HILOS",
                               "T / MAYUS+T MAS / MENOS HILOS",
                               "K           CULLING DE FRUSTUM",
                               "TAB         MOSTRAR / OCULTAR HUD",
                               "P           GUARDAR CAPTURA BMP",
                               "F           PANTALLA COMPLETA",
                               "H           ESTA AYUDA",
                               "ESC         SALIR"};
        const int count = int(sizeof(lines) / sizeof(lines[0]));
        int x = 40, y = 300;
        hud::fillRect(fb_, x - 14, y - 14, W - 2 * x + 28, count * 16 + 26, Vec3(0.0f), 0.62f);
        for (int i = 0; i < count; ++i) hud::drawText(fb_, x, y + i * 16, lines[i], 2, i == 0 ? yellow : white);
    }

    if (!showHud) return;

    // Performance panel.
    const FrameCounters& c = profiler_.counters;
    hud::fillRect(fb_, 6, 6, 316, 158, Vec3(0.0f), 0.42f);
    int y = 12;
    std::snprintf(text, sizeof(text), "FPS %.1f / %d   RENDER %.2f MS", displayedFps, kTargetFps,
                  profiler_.smoothedFrameMs());
    hud::drawText(fb_, 12, y, text, 2, yellow);
    y += 14;
    std::snprintf(text, sizeof(text), "HILOS %d  TILE %d  OBJ %u/%u", threads(), config_.tileSize,
                  c.drawCalls - c.drawCallsCulled, c.drawCalls);
    hud::drawText(fb_, 12, y, text, 2, white);
    y += 14;
    std::snprintf(text, sizeof(text), "TRIS %u/%u  PART %u", c.trianglesOut, c.trianglesIn, c.particles);
    hud::drawText(fb_, 12, y, text, 2, white);
    y += 18;
    for (int i = 0; i < Profiler::kStages; ++i) {
        Stage s = static_cast<Stage>(i);
        double ms = profiler_.smoothedMs(s);
        std::snprintf(text, sizeof(text), "%-15s %5.2f", stageName(s), ms);
        hud::drawText(fb_, 12, y, text, 2, cyan);
        int bar = std::min(120, int(ms * 8.0));  // 8 pixels per millisecond
        hud::fillRect(fb_, 196, y + 1, bar, 8, yellow, 0.9f);
        y += 13;
    }

    // Timeline bar at the bottom.
    float progress = time_ / timeline::kDuration;
    hud::fillRect(fb_, 12, H - 18, W - 24, 6, Vec3(0.0f), 0.45f);
    hud::fillRect(fb_, 12, H - 18, int(float(W - 24) * progress), 6, yellow, 0.95f);
    std::snprintf(text, sizeof(text), "%s   T %.1f / %.0f S   X%.2f%s", scene_.character().spec().name.c_str(),
                  time_, timeline::kDuration, timeScale, frustumCulling ? "" : "   SIN CULLING");
    hud::drawText(fb_, 12, H - 34, text, 2, white);

    const char* viewNames[] = {"", "VISTA: NORMALES", "VISTA: PROFUNDIDAD", "VISTA: TILES POR HILO"};
    const char* view = viewNames[static_cast<int>(debugView)];
    if (view[0]) hud::drawText(fb_, W - hud::textWidth(view, 2) - 12, 12, view, 2, yellow);
    hud::drawText(fb_, W - hud::textWidth("H: AYUDA", 2) - 12, H - 34, "H: AYUDA", 2, white);
}

}  // namespace tr
