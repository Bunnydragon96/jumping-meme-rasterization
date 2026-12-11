// headless.cpp - Benchmark and frame export. Neither needs a window, so they
// also work over SSH or on machines without a display.
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

#include "app/app.hpp"
#include "render/image_io.hpp"

namespace tr {

namespace {

struct RunResult {
    int threads = 1;
    double stageMs[Profiler::kStages] = {};
    double totalMs = 0.0, minMs = 0.0, maxMs = 0.0;
    double sectionMs[3] = {};  // mesa ride, fall, water
    double trianglesIn = 0.0, trianglesOut = 0.0;
};

// Renders the complete animation once at the fixed 30 FPS time step, as fast
// as the machine allows, and returns the mean cost of every pipeline stage.
RunResult measure(Engine& engine, int threads) {
    engine.setThreads(threads);
    engine.restart();
    engine.showHud = false;
    engine.paused = false;

    // Warm-up: fills caches and lets the worker threads start.
    for (int i = 0; i < 20; ++i) {
        engine.tick(0.0f);
        engine.profiler().endFrame();
    }
    engine.restart();
    engine.profiler().reset();

    const int frames = int(timeline::kDuration * Engine::kTargetFps) - 1;
    double sectionSum[3] = {};
    int sectionCount[3] = {};
    double before = 0.0;
    for (int i = 0; i < frames; ++i) {
        engine.tick(Engine::kFrameTime);
        engine.profiler().endFrame();
        double total = engine.profiler().meanFrameMs() * double(engine.profiler().frames());
        float t = engine.time();
        int section = t < timeline::kLaunchTime ? 0 : (t < timeline::kSplashTime ? 1 : 2);
        sectionSum[section] += total - before;
        ++sectionCount[section];
        before = total;
    }

    RunResult r;
    r.threads = engine.threads();
    const Profiler& p = engine.profiler();
    for (int i = 0; i < Profiler::kStages; ++i) r.stageMs[i] = p.meanMs(static_cast<Stage>(i));
    r.totalMs = p.meanFrameMs();
    r.minMs = p.minFrameMs();
    r.maxMs = p.maxFrameMs();
    r.trianglesIn = p.meanTrianglesIn();
    r.trianglesOut = p.meanTrianglesOut();
    for (int s = 0; s < 3; ++s) r.sectionMs[s] = sectionCount[s] ? sectionSum[s] / sectionCount[s] : 0.0;
    return r;
}

}  // namespace

int runBenchmark(const AppOptions& options) {
    Engine engine(options.engine);
    engine.setCharacter(std::max(0, options.character));
    engine.frustumCulling = options.frustumCulling;

    const int hw = ThreadPool::hardwareThreads();
    std::vector<int> counts;
    if (options.engine.threads > 0) {
        counts.push_back(options.engine.threads);  // a single, explicit configuration
    } else {
        for (int n = 1; n < hw; n *= 2) counts.push_back(n);
        counts.push_back(hw);
    }

    std::printf("Brinco - benchmark del rasterizador\n");
    std::printf("Resolucion %dx%d, tile %d px, %d hilos de hardware, culling %s\n", options.engine.width,
                options.engine.height, options.engine.tileSize, hw, options.frustumCulling ? "activo" : "inactivo");
    std::printf("Escena: %zu instancias de %zu modelos .obj, %zu triangulos en total. Personaje: %s\n",
                engine.scene().world().instanceCount(), engine.scene().models().loadedCount(),
                engine.scene().world().triangleCount(), engine.scene().character().spec().name.c_str());
    std::printf("Cada corrida renderiza la animacion completa (%d cuadros) sin limite de velocidad.\n\n",
                int(timeline::kDuration * Engine::kTargetFps) - 1);

    std::vector<RunResult> results;
    for (int n : counts) {
        RunResult best;
        for (int run = 0; run < std::max(1, options.benchmarkRuns); ++run) {
            RunResult r = measure(engine, n);
            if (run == 0 || r.totalMs < best.totalMs) best = r;
        }
        results.push_back(best);
        std::printf("  %2d hilo(s): %.2f ms/cuadro\n", best.threads, best.totalMs);
        std::fflush(stdout);
    }

    const RunResult& base = results.front();
    std::printf("\n%-6s %9s %9s %9s %9s %9s %9s %9s %10s\n", "Hilos", "Geom", "Binning", "Raster", "Partic",
                "Total ms", "FPS max", "Speedup", "Eficiencia");
    for (const RunResult& r : results) {
        double speedup = base.totalMs / r.totalMs;
        std::printf("%-6d %9.3f %9.3f %9.3f %9.3f %9.3f %9.1f %8.2fx %9.0f%%\n", r.threads,
                    r.stageMs[int(Stage::Geometry)], r.stageMs[int(Stage::Binning)], r.stageMs[int(Stage::Raster)],
                    r.stageMs[int(Stage::Particles)], r.totalMs, 1000.0 / r.totalMs, speedup,
                    100.0 * speedup * base.threads / r.threads);
    }

    const RunResult& last = results.back();
    std::printf("\nCosto por seccion de la animacion con %d hilo(s), ms/cuadro:\n", last.threads);
    std::printf("  Recorrido en la meseta (0-4 s): %.3f\n  Caida con trucos (4-14 s):      %.3f\n"
                "  Navegacion en el mar (14-21 s): %.3f\n",
                last.sectionMs[0], last.sectionMs[1], last.sectionMs[2]);
    std::printf("Triangulos por cuadro: %.0f enviados, %.0f rasterizados (despues de culling y clipping)\n",
                last.trianglesIn, last.trianglesOut);
    std::printf("Presupuesto a %d FPS: %.2f ms por cuadro. Cuadro mas lento: %.2f ms.\n\n", Engine::kTargetFps,
                1000.0 / Engine::kTargetFps, last.maxMs);

    if (!options.csvPath.empty()) {
        FILE* f = std::fopen(options.csvPath.c_str(), "w");
        if (!f) {
            std::fprintf(stderr, "No se pudo escribir %s\n", options.csvPath.c_str());
            return 1;
        }
        std::fprintf(f, "hilos");
        for (int i = 0; i < Profiler::kStages; ++i) std::fprintf(f, ",%s_ms", stageName(static_cast<Stage>(i)));
        std::fprintf(f, ",total_ms,min_ms,max_ms,fps_max,speedup,meseta_ms,caida_ms,mar_ms\n");
        for (const RunResult& r : results) {
            std::fprintf(f, "%d", r.threads);
            for (int i = 0; i < Profiler::kStages; ++i) std::fprintf(f, ",%.4f", r.stageMs[i]);
            std::fprintf(f, ",%.4f,%.4f,%.4f,%.2f,%.3f,%.4f,%.4f,%.4f\n", r.totalMs, r.minMs, r.maxMs,
                         1000.0 / r.totalMs, base.totalMs / r.totalMs, r.sectionMs[0], r.sectionMs[1],
                         r.sectionMs[2]);
        }
        std::fclose(f);
        std::printf("Resultados guardados en %s\n", options.csvPath.c_str());
    }
    return 0;
}

int runExport(const AppOptions& options) {
    Engine engine(options.engine);
    engine.setCharacter(std::max(0, options.character));
    engine.showHud = options.showHud;
    engine.frustumCulling = options.frustumCulling;
    engine.restart();

    std::error_code ec;
    std::filesystem::create_directories(options.exportDir, ec);  // ok if it already exists

    const float end = std::min(options.exportEnd, timeline::kDuration - Engine::kFrameTime);
    const int lastFrame = int(end * Engine::kTargetFps + 0.5f);
    const int firstFrame = int(std::max(0.0f, options.exportStart) * Engine::kTargetFps + 0.5f);
    std::printf("Exportando cuadros %d a %d (%d FPS) de %s en '%s'\n", firstFrame, lastFrame, Engine::kTargetFps,
                engine.scene().character().spec().name.c_str(), options.exportDir.c_str());

    int written = 0;
    for (int frame = 0; frame <= lastFrame; ++frame) {
        // Frame 0 shows t = 0; every later frame advances exactly 1/30 s. All
        // frames are simulated (even the skipped ones) so particles match.
        engine.tick(frame == 0 ? 0.0f : Engine::kFrameTime);
        engine.profiler().endFrame();
        if (frame < firstFrame) continue;
        char name[64];
        std::snprintf(name, sizeof(name), "/cuadro_%05d.bmp", frame);
        if (!saveBmp(engine.framebuffer(), options.exportDir + name)) {
            std::fprintf(stderr, "No se pudo escribir %s%s (existe la carpeta?)\n", options.exportDir.c_str(), name);
            return 1;
        }
        ++written;
    }
    std::printf("%d cuadros escritos.\n", written);
    std::printf("Para crear el video a %d FPS con ffmpeg:\n"
                "  ffmpeg -framerate %d -start_number %d -i \"%s/cuadro_%%05d.bmp\" -c:v libx264 -pix_fmt yuv420p "
                "-r %d brinco.mp4\n",
                Engine::kTargetFps, Engine::kTargetFps, firstFrame, options.exportDir.c_str(), Engine::kTargetFps);
    return 0;
}

}  // namespace tr
