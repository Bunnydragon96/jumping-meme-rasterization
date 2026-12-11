// window_app.cpp - Interactive mode: an SDL2 window that shows the software
// framebuffer, with keyboard controls and a 30 FPS frame limiter.
// SDL2 is used only to open the window, read the keyboard and copy the final
// image to the screen. Every pixel is computed by our own rasterizer.
#define SDL_MAIN_HANDLED
#include <SDL.h>

#include <cstdio>
#include <string>

#include "app/app.hpp"
#include "render/image_io.hpp"

namespace tr {

namespace {

constexpr float kOrbitSpeed = 100.0f;  // degrees per second
constexpr float kZoomSpeed = 1.2f;     // zoom factor per second (as exponent base)
const float kTimeScales[] = {0.25f, 0.5f, 1.0f, 2.0f};

double secondsNow() { return double(SDL_GetPerformanceCounter()) / double(SDL_GetPerformanceFrequency()); }

}  // namespace

int runWindow(const AppOptions& options) {
    SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        std::fprintf(stderr, "No se pudo iniciar SDL: %s\n", SDL_GetError());
        return 1;
    }

    const int width = options.engine.width, height = options.engine.height;
    // Start with a window that fits on common laptop screens; it can be resized.
    SDL_DisplayMode mode;
    int winH = height, winW = width;
    if (SDL_GetCurrentDisplayMode(0, &mode) == 0 && mode.h > 0 && winH > mode.h - 120) {
        winH = mode.h - 120;
        winW = winH * width / height;
    }
    SDL_Window* window = SDL_CreateWindow("Brinco - Animacion por rasterizacion", SDL_WINDOWPOS_CENTERED,
                                          SDL_WINDOWPOS_CENTERED, winW, winH, SDL_WINDOW_RESIZABLE);
    if (!window) {
        std::fprintf(stderr, "No se pudo crear la ventana: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");  // linear filtering when the window is scaled
    SDL_Renderer* renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED);
    if (!renderer) renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
    if (!renderer) {
        std::fprintf(stderr, "No se pudo crear el renderer: %s\n", SDL_GetError());
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }
    SDL_RenderSetLogicalSize(renderer, width, height);  // keeps the 9:16 aspect ratio (letterbox)
    SDL_Texture* texture =
        SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, width, height);

    Engine engine(options.engine);
    engine.showHud = options.showHud;
    engine.paused = options.startPaused;
    engine.frustumCulling = options.frustumCulling;
    if (options.character >= 0) {
        engine.setCharacter(options.character);
    } else {
        engine.beginSelection();  // start on the character selection screen
        engine.showHud = false;
    }

    std::printf("Brinco en ejecucion: %dx%d, %d hilo(s), limite de %d FPS. Presione H para ver los controles.\n",
                width, height, engine.threads(), Engine::kTargetFps);

    int timeScaleIndex = 2, screenshotCount = 0;
    bool running = true, fullscreen = false;
    double lastFrameStart = secondsNow();
    double fpsWindowStart = lastFrameStart;
    int fpsFrames = 0;

    while (running) {
        const double frameStart = secondsNow();
        // Real time since the previous frame. The limiter keeps it at 1/30 s;
        // if the machine is slower, the animation still advances in real time.
        float dt = float(frameStart - lastFrameStart);
        dt = std::max(Engine::kFrameTime, std::min(dt, 0.1f));
        lastFrameStart = frameStart;

        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) running = false;
            if (e.type != SDL_KEYDOWN || e.key.repeat) continue;
            const bool shift = (e.key.keysym.mod & KMOD_SHIFT) != 0;
            if (engine.selecting()) {
                // Selection screen: only choosing, starting and quitting.
                switch (e.key.keysym.sym) {
                    case SDLK_ESCAPE: running = false; break;
                    case SDLK_LEFT: case SDLK_a: engine.cycleCharacter(-1); break;
                    case SDLK_RIGHT: case SDLK_d: engine.cycleCharacter(1); break;
                    case SDLK_RETURN: case SDLK_KP_ENTER: case SDLK_SPACE:
                        engine.confirmSelection();
                        engine.showHud = options.showHud;
                        break;
                    case SDLK_f: case SDLK_F11:
                        fullscreen = !fullscreen;
                        SDL_SetWindowFullscreen(window, fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
                        break;
                    default: break;
                }
                continue;
            }
            switch (e.key.keysym.sym) {
                case SDLK_ESCAPE: running = false; break;
                case SDLK_SPACE: engine.paused = !engine.paused; break;
                case SDLK_r: engine.restart(); break;
                case SDLK_e:
                    engine.showHelp = false;
                    engine.showHud = false;
                    engine.beginSelection();
                    break;
                case SDLK_n: if (engine.paused) engine.stepOneFrame(); break;
                case SDLK_c: engine.camera().resetUser(); break;
                case SDLK_h: case SDLK_F1: engine.showHelp = !engine.showHelp; break;
                case SDLK_TAB: engine.showHud = !engine.showHud; break;
                case SDLK_k: engine.frustumCulling = !engine.frustumCulling; break;
                case SDLK_1: engine.debugView = DebugView::Shaded; break;
                case SDLK_2: engine.debugView = DebugView::Normals; break;
                case SDLK_3: engine.debugView = DebugView::Depth; break;
                case SDLK_4: engine.debugView = DebugView::Tiles; break;
                case SDLK_MINUS:
                    timeScaleIndex = std::max(0, timeScaleIndex - 1);
                    engine.timeScale = kTimeScales[timeScaleIndex];
                    break;
                case SDLK_EQUALS: case SDLK_PLUS:
                    timeScaleIndex = std::min(3, timeScaleIndex + 1);
                    engine.timeScale = kTimeScales[timeScaleIndex];
                    break;
                case SDLK_t: {
                    int maxThreads = ThreadPool::hardwareThreads();
                    int n = engine.threads() + (shift ? -1 : 1);
                    if (n > maxThreads) n = 1;
                    if (n < 1) n = maxThreads;
                    engine.setThreads(n);
                    engine.profiler().reset();
                    break;
                }
                case SDLK_f: case SDLK_F11:
                    fullscreen = !fullscreen;
                    SDL_SetWindowFullscreen(window, fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
                    break;
                case SDLK_p: {
                    char name[64];
                    std::snprintf(name, sizeof(name), "captura_%03d.bmp", ++screenshotCount);
                    if (saveBmp(engine.framebuffer(), name)) std::printf("Captura guardada: %s\n", name);
                    break;
                }
                default: break;
            }
        }

        // Orbit camera: only while paused, as in a photo mode.
        if (engine.paused && !engine.selecting()) {
            const Uint8* keys = SDL_GetKeyboardState(nullptr);
            float az = 0.0f, el = 0.0f;
            if (keys[SDL_SCANCODE_LEFT] || keys[SDL_SCANCODE_A]) az -= 1.0f;
            if (keys[SDL_SCANCODE_RIGHT] || keys[SDL_SCANCODE_D]) az += 1.0f;
            if (keys[SDL_SCANCODE_UP] || keys[SDL_SCANCODE_W]) el += 1.0f;
            if (keys[SDL_SCANCODE_DOWN] || keys[SDL_SCANCODE_S]) el -= 1.0f;
            engine.camera().orbit(az * kOrbitSpeed * dt, el * kOrbitSpeed * 0.6f * dt);
            if (keys[SDL_SCANCODE_Z]) engine.camera().zoom(std::pow(kZoomSpeed, -dt * 4.0f));
            if (keys[SDL_SCANCODE_X]) engine.camera().zoom(std::pow(kZoomSpeed, dt * 4.0f));
        }

        engine.tick(dt);

        {
            ScopedTimer timer(engine.profiler(), Stage::Present);
            const Framebuffer& fb = engine.framebuffer();
            SDL_UpdateTexture(texture, nullptr, fb.color.data(), fb.width * int(sizeof(uint32_t)));
            SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
            SDL_RenderClear(renderer);
            SDL_RenderCopy(renderer, texture, nullptr, nullptr);
            SDL_RenderPresent(renderer);
        }
        engine.profiler().endFrame();

        // Frame limiter: sleep for most of the remaining time, then spin for
        // the last millisecond to hit 30 FPS precisely.
        const double target = frameStart + double(Engine::kFrameTime);
        for (;;) {
            double remaining = target - secondsNow();
            if (remaining <= 0.0) break;
            if (remaining > 0.002) SDL_Delay(Uint32((remaining - 0.001) * 1000.0));
        }

        ++fpsFrames;
        double now = secondsNow();
        if (now - fpsWindowStart >= 0.5) {
            engine.displayedFps = float(fpsFrames / (now - fpsWindowStart));
            fpsFrames = 0;
            fpsWindowStart = now;
        }
    }

    std::printf("\n%s", engine.profiler().report(engine.threads()).c_str());

    SDL_DestroyTexture(texture);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}

}  // namespace tr
