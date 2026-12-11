// main.cpp - Command line parsing and mode selection.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <string>

#include "app/app.hpp"
#include "core/assets.hpp"
#include "scene/character.hpp"

namespace {

void printUsage() {
    std::printf(
        "Brinco - Animacion 3D por rasterizacion en CPU (COMP 4046)\n\n"
        "Uso: brinco [opciones]\n\n"
        "Modos:\n"
        "  (sin opciones)        Abre la ventana interactiva a 30 FPS\n"
        "  --benchmark           Mide el rendimiento con 1, 2, 4... hilos y termina\n"
        "  --export CARPETA      Guarda la animacion como imagenes BMP (30 por segundo)\n\n"
        "Opciones generales:\n"
        "  --width N             Ancho de la imagen en pixeles (por defecto 540)\n"
        "  --height N            Alto de la imagen en pixeles (por defecto 960)\n"
        "  --threads N           Cantidad de hilos (por defecto: todos los disponibles)\n"
        "  --tile N              Lado del tile del rasterizador en pixeles (por defecto 64)\n"
        "  --no-cull             Desactiva el culling de frustum (para comparar)\n"
        "  --no-hud              Oculta el panel de rendimiento\n"
        "  --paused              Inicia la ventana en pausa\n"
        "  --personaje NOMBRE    brinco o voltio; en la ventana omite la pantalla de seleccion\n"
        "  --assets CARPETA      Carpeta con los modelos .obj (por defecto se busca sola)\n\n"
        "Opciones del benchmark:\n"
        "  --csv ARCHIVO         Archivo CSV de resultados (por defecto benchmark.csv)\n"
        "  --runs N              Repeticiones por configuracion; se reporta la mejor\n\n"
        "Opciones de exportacion:\n"
        "  --from S / --to S     Intervalo en segundos (por defecto 0 a 21)\n\n"
        "  --help                Muestra esta ayuda\n");
}

bool parseInt(const char* text, int minValue, int maxValue, int* out) {
    char* end = nullptr;
    long v = std::strtol(text, &end, 10);
    if (end == text || *end != '\0' || v < minValue || v > maxValue) return false;
    *out = static_cast<int>(v);
    return true;
}

}  // namespace

int run(const tr::AppOptions& opt);

int main(int argc, char** argv) {
    tr::AppOptions opt;
    tr::assets::setExecutablePath(argc > 0 ? argv[0] : nullptr);

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        auto needValue = [&](const char* name) -> const char* {
            if (i + 1 >= argc) {
                std::fprintf(stderr, "Falta el valor de %s\n", name);
                std::exit(2);
            }
            return argv[++i];
        };
        auto intOption = [&](const char* name, int lo, int hi, int* out) {
            const char* value = needValue(name);
            if (!parseInt(value, lo, hi, out)) {
                std::fprintf(stderr, "Valor invalido para %s: '%s' (permitido: %d a %d)\n", name, value, lo, hi);
                std::exit(2);
            }
        };

        if (arg == "--help" || arg == "-h") {
            printUsage();
            return 0;
        } else if (arg == "--width") {
            intOption("--width", 64, 4096, &opt.engine.width);
        } else if (arg == "--height") {
            intOption("--height", 64, 4096, &opt.engine.height);
        } else if (arg == "--threads") {
            intOption("--threads", 1, 64, &opt.engine.threads);
        } else if (arg == "--tile") {
            intOption("--tile", 8, 512, &opt.engine.tileSize);
        } else if (arg == "--runs") {
            intOption("--runs", 1, 20, &opt.benchmarkRuns);
        } else if (arg == "--no-cull") {
            opt.frustumCulling = false;
        } else if (arg == "--no-hud") {
            opt.showHud = false;
        } else if (arg == "--paused") {
            opt.startPaused = true;
        } else if (arg == "--personaje" || arg == "--character") {
            const char* value = needValue("--personaje");
            opt.character = tr::findCharacter(value);
            if (opt.character < 0) {
                std::fprintf(stderr, "Personaje desconocido: '%s' (opciones: brinco, voltio)\n", value);
                return 2;
            }
        } else if (arg == "--assets") {
            tr::assets::setOverride(needValue("--assets"));
        } else if (arg == "--benchmark") {
            opt.benchmark = true;
        } else if (arg == "--csv") {
            opt.csvPath = needValue("--csv");
        } else if (arg == "--export") {
            opt.exportDir = needValue("--export");
        } else if (arg == "--from") {
            opt.exportStart = static_cast<float>(std::atof(needValue("--from")));
        } else if (arg == "--to") {
            opt.exportEnd = static_cast<float>(std::atof(needValue("--to")));
        } else {
            std::fprintf(stderr, "Opcion desconocida: %s\n\n", arg.c_str());
            printUsage();
            return 2;
        }
    }

    try {
        return run(opt);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "Error: %s\n", e.what());
        return 1;
    }
}

int run(const tr::AppOptions& options) {
    tr::AppOptions opt = options;
    if (opt.benchmark) return tr::runBenchmark(opt);
    if (!opt.exportDir.empty()) {
        opt.showHud = false;  // exported frames are always clean
        return tr::runExport(opt);
    }
#ifdef BRINCO_HAS_WINDOW
    return tr::runWindow(opt);
#else
    std::fprintf(stderr, "Este ejecutable se compilo sin ventana (BRINCO_BUILD_WINDOW=OFF).\n"
                         "Use --benchmark o --export CARPETA.\n");
    return 2;
#endif
}
