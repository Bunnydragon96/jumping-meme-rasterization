// modelgen.cpp - Modeling tool of the project (not part of the animation).
//
// This is how the predefined models in assets/models were authored: each one
// is described here once, from basic shapes (boxes, spheres, cylinders,
// lofts...) and written as a Wavefront .obj file. The files are committed to
// the repository, so the animation program never runs this code: it only
// loads the .obj files and places them with translation, rotation and scale.
//
// Run it again only to change a model:
//   cmake --build build --target brinco_modelgen
//   ./build/brinco_modelgen assets/models
#include <cstdio>
#include <filesystem>
#include <string>

#include "anim/timeline.hpp"
#include "primitives.hpp"
#include "render/obj_io.hpp"

namespace tr {
namespace {

using namespace prim;
namespace fs = std::filesystem;

std::string g_root;
int g_written = 0;
size_t g_triangles = 0;

void save(const std::string& name, Mesh m, const char* description) {
    m.computeBounds();
    fs::path path = fs::path(g_root) / (name + ".obj");
    fs::create_directories(path.parent_path());
    std::string header = "# Brinco (COMP 4046) - modelo original: " + name + "\n# " + description +
                         "\n# Creado con tools/modelgen; unidades en metros, +Y arriba, frente hacia -Z.\n";
    if (!saveObj(m, path.string(), header)) {
        std::fprintf(stderr, "No se pudo escribir %s\n", path.string().c_str());
        std::exit(1);
    }
    std::printf("  %-34s %6zu triangulos\n", (name + ".obj").c_str(), m.triangleCount());
    ++g_written;
    g_triangles += m.triangleCount();
}

// =================================================================== scenery

const Vec3 kGrass{0.42f, 0.66f, 0.26f};
const Vec3 kGrassDark{0.30f, 0.54f, 0.22f};
const Vec3 kSandstone{0.82f, 0.72f, 0.54f};
const Vec3 kWood{0.62f, 0.42f, 0.24f};
const Vec3 kRock{0.56f, 0.52f, 0.48f};
const Vec3 kStrata[] = {{0.80f, 0.62f, 0.40f}, {0.70f, 0.49f, 0.33f}, {0.78f, 0.58f, 0.38f}, {0.63f, 0.44f, 0.31f},
                        {0.74f, 0.55f, 0.37f}, {0.58f, 0.42f, 0.31f}, {0.50f, 0.40f, 0.34f}};

Mat4 alignY(const Vec3& dir, const Vec3& origin) {
    Vec3 ref = std::fabs(dir.y) < 0.9f ? Vec3{0, 1, 0} : Vec3{1, 0, 0};
    Vec3 x = normalize(cross(dir, ref));
    return fromBasis(x, dir, cross(x, dir), origin);
}

Mesh makePalm(uint32_t seed) {
    Rng rng(seed);
    Mesh m;
    const float leanDir = rng.range(0.0f, kTwoPi), lean = rng.range(0.12f, 0.30f);
    const int segments = 7;
    const float segLen = rng.range(0.85f, 1.05f);
    Vec3 p{0, -0.2f, 0};
    for (int i = 0; i < segments; ++i) {
        float a = lean * float(i + 1) / segments;
        Vec3 dir = normalize(Vec3{std::sin(a) * std::cos(leanDir), std::cos(a), std::sin(a) * std::sin(leanDir)});
        float r0 = 0.27f - 0.02f * i;
        Vec3 color = i % 2 ? Vec3{0.56f, 0.41f, 0.27f} : Vec3{0.47f, 0.34f, 0.22f};
        m.append(cylinder(r0, r0 - 0.03f, segLen * 1.04f, 7, color, false), alignY(dir, p));
        p += dir * segLen;
    }
    for (int i = 0; i < 3; ++i) {
        float a = kTwoPi * i / 3.0f + 0.4f;
        m.append(sphere(0.17f, 7, 5, {0.36f, 0.25f, 0.14f}),
                 translate(p + Vec3{std::cos(a) * 0.22f, -0.12f, std::sin(a) * 0.22f}));
    }
    const int leaves = 9;
    for (int i = 0; i < leaves; ++i) {
        float angle = kTwoPi * i / leaves + rng.range(-0.2f, 0.2f);
        float len = rng.range(2.7f, 3.6f), droop = rng.range(0.8f, 1.25f);
        Vec3 radial{std::cos(angle), 0, std::sin(angle)}, tangent{-std::sin(angle), 0, std::cos(angle)};
        Vec3 green = Vec3{0.20f, 0.56f, 0.20f} * rng.range(0.85f, 1.15f);
        auto point = [&](float u, float side) {
            float w = 0.5f * std::sin(kPi * std::min(u * 0.92f + 0.08f, 1.0f));
            float y = 1.0f * u - 2.0f * u * u * droop + (side == 0.0f ? 0.2f * w : 0.0f);
            return p + radial * (u * len) + tangent * (side * w) + Vec3{0, y, 0};
        };
        const int steps = 6;
        for (int j = 0; j < steps; ++j) {
            float u0 = float(j) / steps, u1 = float(j + 1) / steps;
            m.addFlatQuad(point(u0, -1), point(u0, 0), point(u1, 0), point(u1, -1), green, {0, 1, 0});
            m.addFlatQuad(point(u0, 0), point(u0, 1), point(u1, 1), point(u1, 0), green * 0.9f, {0, 1, 0});
        }
    }
    return m;
}

Mesh makeBush(uint32_t seed) {
    Rng rng(seed);
    Mesh m;
    for (int i = 0; i < 4; ++i) {
        Vec3 r{rng.range(0.5f, 0.9f), rng.range(0.4f, 0.65f), rng.range(0.5f, 0.9f)};
        Vec3 c{rng.range(-0.6f, 0.6f), r.y * 0.6f, rng.range(-0.6f, 0.6f)};
        m.append(ellipsoid(r, 8, 6, kGrassDark * rng.range(0.85f, 1.2f)), translate(c));
    }
    const Vec3 petals[] = {{0.95f, 0.25f, 0.30f}, {1.0f, 0.82f, 0.25f}, {0.98f, 0.55f, 0.75f}};
    for (int i = 0; i < 5; ++i) {
        Vec3 c{rng.range(-0.8f, 0.8f), rng.range(0.55f, 0.9f), rng.range(-0.8f, 0.8f)};
        m.append(sphere(0.11f, 6, 4, petals[i % 3]), translate(c));
    }
    return m;
}

Mesh makeRuin(uint32_t seed) {
    Rng rng(seed);
    Mesh m;
    float y = 0.0f;
    int blocks = 2 + int(seed % 2);
    for (int i = 0; i < blocks; ++i) {
        float h = rng.range(0.5f, 0.8f) * (1.0f - 0.15f * i);
        Mat4 xf = translate({rng.range(-0.15f, 0.15f), y + h, rng.range(-0.15f, 0.15f)}) *
                  rotateY(rng.range(-0.35f, 0.35f));
        m.append(box({h, h, h}, kSandstone * rng.range(0.88f, 1.05f)), xf);
        y += h * 2.0f;
    }
    m.append(box({0.5f, 0.06f, 0.5f}, kGrassDark), translate({0, y + 0.04f, 0}));
    return m;
}

Mesh makeIslet(uint32_t seed) {
    return loft({{0.0f, 1.0f, 1.0f}, {-0.14f, 1.03f, 1.03f}, {-0.55f, 0.66f, 0.66f}, {-1.05f, 0.32f, 0.32f},
                 {-1.6f, 0.05f, 0.05f}},
                11, seed, 0.10f, [](int k) { return k == 0 ? kGrassDark * 0.9f : kStrata[(k + 1) % 7]; }, kGrass);
}

// Mesa with its real size (the launch mesa) or unit size (height 1, radius 1,
// for the distant mesas, which are scaled per instance).
Mesh makeMesa(float height, float rx, float rz, float lip, uint32_t seed, int sides) {
    std::vector<LoftRing> rings = {{height, rx, rz},
                                   {height - lip, rx * 1.05f, rz * 1.03f},
                                   {height * 0.90f, rx * 0.92f, rz * 0.94f},
                                   {height * 0.75f, rx * 0.74f, rz * 0.82f},
                                   {height * 0.50f, rx * 0.60f, rz * 0.69f},
                                   {height * 0.25f, rx * 0.65f, rz * 0.71f},
                                   {height * 0.07f, rx * 0.78f, rz * 0.80f},
                                   {-lip, rx * 0.88f, rz * 0.87f}};
    return loft(rings, sides, seed, 0.06f, [](int k) { return k == 0 ? kGrassDark * 0.85f : kStrata[k % 7]; }, kGrass);
}

Mesh makeCloud(uint32_t seed) {
    Rng rng(seed);
    Mesh m;
    for (int i = 0; i < 6; ++i) {
        Vec3 r{rng.range(3.0f, 5.0f), rng.range(1.7f, 2.6f), rng.range(2.6f, 4.0f)};
        Vec3 c{rng.range(-6.0f, 6.0f), rng.range(-0.4f, 1.0f), rng.range(-3.0f, 3.0f)};
        m.append(ellipsoid(r, 12, 8, Vec3(rng.range(0.94f, 1.0f))), translate(c));
    }
    return m;
}

void writeScenery() {
    using namespace timeline;
    std::printf("Escenario:\n");

    save("escenario/mar", grid(1.0f, 1.0f, 40, 40, {0.05f, 0.38f, 0.44f}),
         "Plano de 1 x 1 m con 40 x 40 celdas; se escala a 1600 m en la escena.");
    save("escenario/meseta", makeMesa(kMesaTop, 22.0f, 46.0f, 3.0f, 5, 18),
         "Meseta del salto, a tamano real (120 m de alto).");
    save("escenario/meseta_lejana_1", makeMesa(1.0f, 1.0f, 1.0f, 0.03f, 11, 14),
         "Meseta unitaria (1 m de alto y de radio); se escala por instancia.");
    save("escenario/meseta_lejana_2", makeMesa(1.0f, 1.0f, 1.0f, 0.03f, 12, 14),
         "Segunda variante de la meseta unitaria.");

    save("escenario/losa_camino", box({1.6f, 0.075f, 1.4f}, kSandstone),
         "Losa de piedra del camino; se repite con traslacion y un giro pequeno.");

    const float rampLen = std::sqrt(kRampLength * kRampLength + kRampHeight * kRampHeight);
    Mesh ramp = box({1.6f, 0.08f, rampLen * 0.5f + 0.4f}, kWood);
    for (float side : {-1.0f, 1.0f})
        ramp.append(box({0.09f, 0.14f, rampLen * 0.5f + 0.4f}, {1.0f, 0.83f, 0.25f}), translate({side * 1.6f, 0.06f, 0}));
    save("escenario/rampa", ramp, "Rampa de madera con barandas; se inclina con una rotacion en X.");
    save("escenario/poste", box({0.14f, 0.75f, 0.14f}, kWood * 0.8f), "Poste de madera junto a la rampa.");

    Mesh arch;
    for (float side : {-1.0f, 1.0f}) {
        arch.append(box({0.55f, 3.2f, 0.55f}, kSandstone), translate({side * 3.4f, 3.2f, 0}));
        arch.append(box({0.72f, 0.2f, 0.72f}, kSandstone * 0.9f), translate({side * 3.4f, 6.6f, 0}));
    }
    arch.append(box({4.4f, 0.4f, 0.62f}, kSandstone * 1.04f), translate({0, 7.2f, 0}));
    arch.append(box({1.0f, 0.3f, 0.66f}, {0.2f, 0.72f, 0.7f}), translate({0, 7.2f, 0}));
    save("escenario/arco", arch, "Arco de piedra que marca el salto.");

    Mesh pennants;
    const Vec3 flagColors[] = {{0.96f, 0.42f, 0.36f}, {0.2f, 0.78f, 0.74f}, {1.0f, 0.83f, 0.25f}};
    for (int i = 0; i < 9; ++i) {
        float x = -2.6f + 0.65f * i, y = 6.75f - 0.25f * std::sin(kPi * i / 8.0f);
        pennants.addFlatTriangle({x - 0.28f, y, 0}, {x + 0.28f, y, 0}, {x, y - 0.75f, 0}, flagColors[i % 3], {0, 0, 1});
    }
    save("escenario/banderines", pennants, "Hilera de banderines del arco (doble cara).");

    save("escenario/parcho_grama", ellipsoid({1.0f, 1.0f, 1.0f}, 9, 4, kGrassDark),
         "Elipsoide unitario; se aplana con una escala no uniforme.");

    for (uint32_t s = 0; s < 3; ++s)
        save("escenario/palma_" + std::to_string(s + 1), makePalm(101 + s * 17), "Palma con tronco curvo y 9 hojas.");
    for (uint32_t s = 0; s < 3; ++s)
        save("escenario/arbusto_" + std::to_string(s + 1), makeBush(211 + s * 13), "Arbusto con flores.");
    for (uint32_t s = 0; s < 4; ++s)
        save("escenario/roca_" + std::to_string(s + 1), rock({1.0f, 0.75f, 0.9f}, 31 + s * 7, kRock * (0.9f + 0.08f * s)),
             "Roca de caras planas (esfera deformada).");
    for (uint32_t s = 0; s < 3; ++s)
        save("escenario/ruina_" + std::to_string(s + 1), makeRuin(401 + s), "Columna de bloques de arenisca con musgo.");
    save("escenario/islote_1", makeIslet(61), "Islote flotante de radio 1 m; se escala por instancia.");
    save("escenario/islote_2", makeIslet(67), "Segunda variante del islote flotante.");

    Mesh hoop = torus(3.0f, 0.2f, 32, 8, {1.0f, 0.78f, 0.2f});
    for (int i = 0; i < 8; ++i) {
        float a = kTwoPi * i / 8.0f;
        hoop.append(sphere(0.32f, 8, 6, {0.2f, 0.85f, 0.8f}), translate({3.0f * std::cos(a), 0, 3.0f * std::sin(a)}));
    }
    save("escenario/aro", hoop, "Aro dorado de 3 m de radio con 8 luces.");

    for (uint32_t s = 0; s < 2; ++s)
        save("escenario/columna_roca_" + std::to_string(s + 1),
             loft({{1.0f, 0.5f, 0.5f}, {0.7f, 0.8f, 0.8f}, {0.3f, 1.0f, 1.0f}, {-0.15f, 1.25f, 1.25f}}, 9, 500 + s,
                  0.12f, [](int k) { return kStrata[(k + 3) % 7]; }, kGrass),
             "Columna de roca unitaria que sale del mar; escala (radio, alto, radio).");

    save("escenario/islote_faro",
         loft({{3.0f, 8, 8}, {1.6f, 11, 11}, {-2.0f, 14, 14}}, 11, 77, 0.1f, [](int k) { return kStrata[(k + 4) % 7]; },
              kGrass),
         "Islote rocoso del faro.");
    Mesh tower;
    const Vec3 white{0.96f, 0.95f, 0.92f}, red{0.88f, 0.24f, 0.2f};
    tower.append(cylinder(2.2f, 1.5f, 16.0f, 14, white), Mat4::identity());
    tower.append(cylinder(2.07f, 1.97f, 2.2f, 14, red, false), translate({0, 4.0f, 0}));
    tower.append(cylinder(1.80f, 1.71f, 2.2f, 14, red, false), translate({0, 10.0f, 0}));
    tower.append(cylinder(2.1f, 2.1f, 0.3f, 14, {0.3f, 0.3f, 0.34f}), translate({0, 16.0f, 0}));
    tower.append(cylinder(1.45f, 0.0f, 1.6f, 14, red), translate({0, 18.1f, 0}));
    tower.append(box({0.5f, 0.9f, 0.1f}, {0.35f, 0.24f, 0.16f}), translate({0, 0.9f, 2.15f}));
    save("escenario/faro", tower, "Torre del faro con franjas rojas.");
    save("escenario/faro_lampara", cylinder(1.0f, 1.0f, 1.8f, 12, {1.0f, 0.93f, 0.55f}), "Lampara del faro (emisiva).");

    Mesh hull = loft({{0.7f, 1.0f, 3.0f}, {0.1f, 0.85f, 2.6f}, {-0.5f, 0.3f, 1.9f}}, 10, 3, 0.0f,
                     [](int k) { return k == 0 ? Vec3{0.95f, 0.95f, 0.92f} : Vec3{0.15f, 0.4f, 0.6f}; }, kWood);
    hull.append(cylinder(0.07f, 0.05f, 6.5f, 6, kWood * 0.7f), translate({0, 0.7f, -0.3f}));
    save("escenario/velero_casco", hull, "Casco y mastil del velero.");
    Mesh sails;
    sails.addFlatTriangle({0.03f, 1.3f, -0.2f}, {0.03f, 7.0f, -0.3f}, {0.03f, 1.3f, 2.6f}, {0.98f, 0.97f, 0.93f}, {1, 0, 0});
    sails.addFlatTriangle({0.03f, 1.2f, -0.5f}, {0.03f, 6.4f, -0.36f}, {0.03f, 1.0f, -2.8f}, {0.98f, 0.55f, 0.42f}, {1, 0, 0});
    save("escenario/velero_velas", sails, "Velas del velero (doble cara).");

    Mesh buoy;
    buoy.append(cylinder(0.55f, 0.45f, 0.5f, 10, {0.90f, 0.22f, 0.18f}), translate({0, -0.1f, 0}));
    buoy.append(cylinder(0.45f, 0.12f, 1.3f, 10, {0.90f, 0.22f, 0.18f}), translate({0, 0.4f, 0}));
    buoy.append(cylinder(0.372f, 0.283f, 0.35f, 10, {0.96f, 0.96f, 0.94f}, false), translate({0, 0.75f, 0}));
    buoy.append(sphere(0.17f, 8, 6, {1.0f, 0.9f, 0.35f}), translate({0, 1.8f, 0}));
    save("escenario/boya", buoy, "Boya roja con franja blanca y luz.");

    for (uint32_t s = 0; s < 3; ++s)
        save("escenario/nube_" + std::to_string(s + 1), makeCloud(900 + s), "Nube de 6 elipsoides.");

    save("comun/sombra", disc(1.0f, 20, Vec3(1.0f), Vec3(0.0f)),
         "Disco de radio 1 m que se oscurece hacia el centro (sombra de mancha).");
}

// ================================================================ characters
// Both riders share one skeleton: torso origin at its center, head origin at
// the neck, limb pieces of unit size (scaled to the bone length at run time),
// board origin at the center of the deck and forward towards -Z.

const Vec3 kThruster{0.27f, -0.07f, 0.55f};

void writeBoard(const std::string& dir, const Vec3& deck, const Vec3& trim, const Vec3& metal, const Vec3& glow,
                bool squareNose) {
    Mesh board, boardGlow;
    if (squareNose) {
        board.append(box({0.33f, 0.05f, 0.80f}, deck), translate({0, -0.06f, 0}));
        board.append(cylinder(0.33f, 0.33f, 0.10f, 14, deck), translate({0, -0.11f, -0.80f}) * scale({1.0f, 1.0f, 0.55f}));
        board.append(box({0.34f, 0.012f, 0.06f}, trim), translate({0, -0.005f, -0.55f}));
        board.append(box({0.34f, 0.012f, 0.06f}, trim), translate({0, -0.005f, 0.45f}));
    } else {
        board.append(ellipsoid({0.36f, 0.06f, 0.95f}, 18, 8, deck), translate({0, -0.06f, 0}));
        board.append(box({0.05f, 0.008f, 0.45f}, trim), translate({0, 0.0f, -0.05f}));
    }
    board.append(box({0.012f, 0.10f, 0.16f}, trim), translate({0, -0.18f, 0.55f}));
    for (float side : {-1.0f, 1.0f}) {
        Mat4 pod = translate({side * kThruster.x, kThruster.y, kThruster.z}) * rotateX(radians(90.0f));
        board.append(cylinder(0.085f, 0.07f, 0.42f, 10, metal), pod);
        boardGlow.append(cylinder(0.058f, 0.058f, 0.02f, 10, glow), translate({0, 0, 0.415f}) * pod);
    }
    save(dir + "/tabla", board, "Tabla flotante con dos propulsores.");
    save(dir + "/tabla_brillo", boardGlow, "Toberas encendidas de la tabla (emisivas).");
}

void writeBrinco() {
    std::printf("Personaje Brinco (coqui):\n");
    const std::string dir = "personajes/brinco";
    const Vec3 skin{0.45f, 0.70f, 0.26f}, skinDark{0.29f, 0.52f, 0.20f}, belly{0.95f, 0.90f, 0.66f};
    const Vec3 pads{1.00f, 0.62f, 0.22f}, scarf{0.93f, 0.30f, 0.24f};

    writeBoard(dir, {0.42f, 0.30f, 0.78f}, {1.00f, 0.83f, 0.25f}, {0.25f, 0.27f, 0.32f}, {0.45f, 1.0f, 1.0f}, false);

    Mesh torso;
    torso.append(ellipsoid({0.29f, 0.33f, 0.25f}, 16, 12, skin), Mat4::identity());
    torso.append(ellipsoid({0.22f, 0.26f, 0.12f}, 12, 10, belly), translate({0, -0.04f, -0.17f}));
    torso.append(ellipsoid({0.07f, 0.07f, 0.03f}, 8, 6, skinDark), translate({-0.12f, 0.06f, 0.215f}));
    torso.append(ellipsoid({0.07f, 0.07f, 0.03f}, 8, 6, skinDark), translate({0.12f, 0.06f, 0.215f}));
    torso.append(ellipsoid({0.06f, 0.06f, 0.03f}, 8, 6, skinDark), translate({0.0f, -0.12f, 0.235f}));
    torso.append(torus(0.21f, 0.055f, 16, 8, scarf), translate({0, 0.27f, 0}) * scale({1.2f, 1.0f, 1.05f}));
    torso.append(sphere(0.07f, 8, 6, scarf), translate({0, 0.27f, 0.25f}));
    save(dir + "/torso", torso, "Torso con barriga clara y panuelo.");

    Mesh head, eyes;
    head.append(ellipsoid({0.34f, 0.22f, 0.29f}, 18, 12, skin), translate({0, 0.16f, -0.03f}));
    head.append(ellipsoid({0.30f, 0.12f, 0.25f}, 14, 8, belly), translate({0, 0.07f, -0.05f}));
    head.append(ellipsoid({0.24f, 0.014f, 0.06f}, 12, 6, {0.25f, 0.12f, 0.10f}), translate({0, 0.105f, -0.27f}));
    for (float side : {-1.0f, 1.0f}) {
        head.append(sphere(0.13f, 12, 10, skin), translate({side * 0.18f, 0.34f, -0.08f}));
        head.append(ellipsoid({0.06f, 0.04f, 0.03f}, 8, 6, {0.98f, 0.60f, 0.55f}), translate({side * 0.22f, 0.11f, -0.23f}));
        eyes.append(sphere(0.10f, 12, 10, {0.98f, 0.98f, 0.95f}), translate({side * 0.18f, 0.345f, -0.125f}));
        eyes.append(ellipsoid({0.055f, 0.065f, 0.03f}, 10, 8, {0.06f, 0.05f, 0.08f}), translate({side * 0.18f, 0.35f, -0.212f}));
        eyes.append(sphere(0.018f, 6, 5, {1, 1, 1}), translate({side * 0.18f + 0.022f, 0.378f, -0.236f}));
    }
    save(dir + "/cabeza", head, "Cabeza de coqui con boca y mejillas.");
    save(dir + "/ojos", eyes, "Ojos brillantes (material especular).");

    save(dir + "/segmento", cylinder(1.0f, 0.82f, 1.0f, 10, skin, false),
         "Hueso unitario (radio 1, de y = 0 a y = 1); se escala al largo del brazo o la pierna.");
    save(dir + "/articulacion", sphere(1.0f, 10, 8, skin), "Esfera unitaria para hombros, codos, caderas y rodillas.");

    Mesh hand;
    hand.append(ellipsoid({0.07f, 0.08f, 0.045f}, 10, 8, skin), translate({0, 0.05f, 0}));
    for (Vec3 f : {Vec3{-0.06f, 0.14f, 0}, Vec3{0, 0.165f, 0}, Vec3{0.06f, 0.14f, 0}})
        hand.append(sphere(0.036f, 8, 6, pads), translate(f));
    save(dir + "/mano", hand, "Mano con tres dedos de almohadilla.");

    Mesh foot;
    foot.append(ellipsoid({0.085f, 0.045f, 0.17f}, 10, 8, skin), translate({0, -0.03f, -0.09f}));
    for (Vec3 f : {Vec3{-0.07f, -0.04f, -0.26f}, Vec3{0, -0.04f, -0.285f}, Vec3{0.07f, -0.04f, -0.26f}})
        foot.append(sphere(0.042f, 8, 6, pads), translate(f));
    save(dir + "/pie", foot, "Pie largo con tres almohadillas.");

    Mesh tail;
    tail.append(cylinder(0.05f, 0.02f, 0.38f, 6, scarf), scale({1.0f, 0.35f, 1.0f}) * rotateX(radians(90.0f)));
    save(dir + "/accesorio", tail, "Punta del panuelo; ondea con el viento.");
}

void writeVoltio() {
    std::printf("Personaje Voltio (robot):\n");
    const std::string dir = "personajes/voltio";
    const Vec3 shell{0.80f, 0.83f, 0.88f}, shellDark{0.52f, 0.56f, 0.63f}, dark{0.17f, 0.18f, 0.22f};
    const Vec3 orange{1.00f, 0.52f, 0.12f}, screen{0.05f, 0.07f, 0.10f}, cyan{0.35f, 1.0f, 0.95f};

    writeBoard(dir, {0.16f, 0.17f, 0.21f}, orange, {0.55f, 0.58f, 0.64f}, {1.0f, 0.62f, 0.25f}, true);

    Mesh torso;
    torso.append(box({0.25f, 0.29f, 0.21f}, shell), Mat4::identity());
    torso.append(box({0.17f, 0.13f, 0.02f}, dark), translate({0, 0.07f, -0.215f}));
    torso.append(cylinder(0.065f, 0.065f, 0.03f, 12, orange), translate({0, 0.07f, -0.215f}) * rotateX(radians(-90.0f)));
    torso.append(box({0.265f, 0.045f, 0.225f}, orange), translate({0, -0.21f, 0}));
    torso.append(box({0.17f, 0.19f, 0.06f}, shellDark), translate({0, 0.02f, 0.26f}));
    for (float side : {-1.0f, 1.0f}) {
        torso.append(cylinder(0.04f, 0.05f, 0.12f, 8, dark), translate({side * 0.09f, -0.18f, 0.27f}));
        torso.append(sphere(0.085f, 10, 8, shellDark), translate({side * 0.26f, 0.17f, 0.0f}));
    }
    torso.append(cylinder(0.085f, 0.085f, 0.08f, 10, dark), translate({0, 0.28f, -0.02f}));
    save(dir + "/torso", torso, "Torso de robot: caja con nucleo naranja, cinturon y mochila.");

    Mesh head, visor;
    head.append(box({0.26f, 0.19f, 0.23f}, shell), translate({0, 0.21f, -0.03f}));
    head.append(ellipsoid({0.26f, 0.07f, 0.23f}, 14, 6, shell), translate({0, 0.40f, -0.03f}));
    for (float side : {-1.0f, 1.0f})
        head.append(cylinder(0.075f, 0.075f, 0.06f, 12, orange),
                    translate({side * 0.26f, 0.21f, -0.03f}) * rotateZ(radians(side * -90.0f)));
    for (int i = 0; i < 3; ++i)
        head.append(box({0.035f, 0.012f, 0.01f}, dark), translate({0, 0.09f + 0.03f * i, -0.265f}));
    save(dir + "/cabeza", head, "Cabeza cuadrada con orejas de tuerca y rejilla.");
    visor.append(box({0.21f, 0.075f, 0.012f}, screen), translate({0, 0.27f, -0.265f}));
    for (float side : {-1.0f, 1.0f})
        visor.append(box({0.055f, 0.028f, 0.008f}, cyan), translate({side * 0.095f, 0.275f, -0.281f}));
    save(dir + "/ojos", visor, "Visor con ojos de luz (material emisivo).");

    save(dir + "/segmento", cylinder(1.0f, 0.82f, 1.0f, 8, shellDark, false),
         "Hueso unitario metalico; se escala al largo del brazo o la pierna.");
    save(dir + "/articulacion", sphere(1.0f, 10, 8, orange), "Rotula naranja unitaria.");

    Mesh hand;
    hand.append(box({0.06f, 0.06f, 0.04f}, shellDark), translate({0, 0.05f, 0}));
    for (float side : {-1.0f, 1.0f})
        hand.append(box({0.018f, 0.06f, 0.03f}, orange), translate({side * 0.04f, 0.15f, 0}) * rotateZ(radians(side * 12.0f)));
    save(dir + "/mano", hand, "Pinza de dos dedos.");

    Mesh foot;
    foot.append(box({0.09f, 0.05f, 0.16f}, dark), translate({0, -0.03f, -0.10f}));
    foot.append(box({0.095f, 0.035f, 0.05f}, orange), translate({0, -0.04f, -0.27f}));
    save(dir + "/pie", foot, "Bota con puntera naranja.");

    Mesh antenna;
    antenna.append(cylinder(0.014f, 0.010f, 0.30f, 6, dark), Mat4::identity());
    antenna.append(sphere(0.045f, 8, 6, orange), translate({0, 0.32f, 0}));
    save(dir + "/accesorio", antenna, "Antena que se bambolea con el movimiento.");
}

}  // namespace
}  // namespace tr

int main(int argc, char** argv) {
    tr::g_root = argc > 1 ? argv[1] : "assets/models";
    std::printf("Escribiendo modelos en %s\n", tr::g_root.c_str());
    tr::writeScenery();
    tr::writeBrinco();
    tr::writeVoltio();
    std::printf("%d modelos, %zu triangulos en total.\n", tr::g_written, tr::g_triangles);
    return 0;
}
