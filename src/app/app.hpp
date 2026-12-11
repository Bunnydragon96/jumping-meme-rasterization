// app.hpp - Entry points of the three ways to run the program.
#pragma once

#include <string>

#include "app/engine.hpp"

namespace tr {

struct AppOptions {
    EngineConfig engine;
    bool showHud = true;
    bool startPaused = false;
    bool frustumCulling = true;

    // Rider: index into characterRoster(). -1 = show the selection screen in
    // the window (the headless modes then use the first rider).
    int character = -1;

    // Benchmark mode.
    bool benchmark = false;
    std::string csvPath = "benchmark.csv";
    int benchmarkRuns = 1;

    // Export mode.
    std::string exportDir;       // empty = do not export
    float exportStart = 0.0f;
    float exportEnd = 21.0f;
};

// Interactive window (requires SDL2). Returns the process exit code.
int runWindow(const AppOptions& options);

// Renders the whole animation once per thread count and reports timings.
int runBenchmark(const AppOptions& options);

// Writes every frame of the animation as numbered BMP images (30 per second).
int runExport(const AppOptions& options);

}  // namespace tr
