#include "scene/world.hpp"

#include "anim/timeline.hpp"
#include "render/primitives.hpp"

namespace tr {

namespace {

using namespace prim;

// Shared palette of the environment.
const Vec3 kGrass{0.42f, 0.66f, 0.26f};
const Vec3 kGrassDark{0.30f, 0.54f, 0.22f};
const Vec3 kSandstone{0.82f, 0.72f, 0.54f};
const Vec3 kWood{0.62f, 0.42f, 0.24f};
const Vec3 kRock{0.56f, 0.52f, 0.48f};
const Vec3 kStrata[] = {{0.80f, 0.62f, 0.40f}, {0.70f, 0.49f, 0.33f}, {0.78f, 0.58f, 0.38f}, {0.63f, 0.44f, 0.31f},
                        {0.74f, 0.55f, 0.37f}, {0.58f, 0.42f, 0.31f}, {0.50f, 0.40f, 0.34f}};

// Affine matrix whose +Y axis points along `dir`.
Mat4 alignY(const Vec3& dir, const Vec3& origin) {
    Vec3 ref = std::fabs(dir.y) < 0.9f ? Vec3{0, 1, 0} : Vec3{1, 0, 0};
    Vec3 x = normalize(cross(dir, ref));
    return fromBasis(x, dir, cross(x, dir), origin);
}

Mesh makePalm(uint32_t seed) {
    Rng rng(seed);
    Mesh m;
    // Curved trunk made of stacked, slightly rotated segments.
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
        m.append(sphere(0.17f, 7, 5, {0.36f, 0.25f, 0.14f}), translate(p + Vec3{std::cos(a) * 0.22f, -0.12f, std::sin(a) * 0.22f}));
    }
    // Crown of drooping, V-shaped fronds.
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
    m.computeBounds();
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
    m.computeBounds();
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
    m.append(box({0.5f, 0.06f, 0.5f}, kGrassDark), translate({0, y + 0.04f, 0}));  // moss on top
    m.computeBounds();
    return m;
}

// Unit-radius floating islet: flat grassy top, rock tapering to a point below.
Mesh makeIslet(uint32_t seed) {
    return loft({{0.0f, 1.0f, 1.0f}, {-0.14f, 1.03f, 1.03f}, {-0.55f, 0.66f, 0.66f}, {-1.05f, 0.32f, 0.32f},
                 {-1.6f, 0.05f, 0.05f}},
                11, seed, 0.10f, [](int k) { return k == 0 ? kGrassDark * 0.9f : kStrata[(k + 1) % 7]; }, kGrass);
}

// A tall mesa that rises from the sea: wide top, narrower waist.
Mesh makeMesa(float height, float rx, float rz, uint32_t seed, int sides) {
    std::vector<LoftRing> rings = {{height, rx, rz},
                                   {height - 3.0f, rx * 1.05f, rz * 1.03f},
                                   {height * 0.90f, rx * 0.92f, rz * 0.94f},
                                   {height * 0.75f, rx * 0.74f, rz * 0.82f},
                                   {height * 0.50f, rx * 0.60f, rz * 0.69f},
                                   {height * 0.25f, rx * 0.65f, rz * 0.71f},
                                   {height * 0.07f, rx * 0.78f, rz * 0.80f},
                                   {-3.0f, rx * 0.88f, rz * 0.87f}};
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
    m.computeBounds();
    return m;
}

Mesh makeHoop() {
    Mesh m = torus(3.0f, 0.2f, 32, 8, {1.0f, 0.78f, 0.2f});
    for (int i = 0; i < 8; ++i) {
        float a = kTwoPi * i / 8.0f;
        m.append(sphere(0.32f, 8, 6, {0.2f, 0.85f, 0.8f}), translate({3.0f * std::cos(a), 0, 3.0f * std::sin(a)}));
    }
    m.computeBounds();
    return m;
}

Mesh makeBuoy() {
    Mesh m;
    const Vec3 red{0.90f, 0.22f, 0.18f};
    m.append(cylinder(0.55f, 0.45f, 0.5f, 10, red), translate({0, -0.1f, 0}));
    m.append(cylinder(0.45f, 0.12f, 1.3f, 10, red), translate({0, 0.4f, 0}));
    m.append(cylinder(0.372f, 0.283f, 0.35f, 10, {0.96f, 0.96f, 0.94f}, false), translate({0, 0.75f, 0}));
    m.append(sphere(0.17f, 8, 6, {1.0f, 0.9f, 0.35f}), translate({0, 1.8f, 0}));
    m.computeBounds();
    return m;
}

}  // namespace

const Mesh* World::store(Mesh mesh) {
    mesh.computeBounds();
    meshes_.push_back(std::make_unique<Mesh>(std::move(mesh)));
    return meshes_.back().get();
}

World::Instance& World::place(const Mesh* mesh, const Mat4& base, const Material& material) {
    Instance inst;
    inst.mesh = mesh;
    inst.base = base;
    inst.material = material;
    instances_.push_back(inst);
    return instances_.back();
}

size_t World::triangleCount() const {
    size_t n = 0;
    for (const Instance& i : instances_) n += i.mesh->triangleCount();
    return n;
}

World::World() {
    foliage_.doubleSided = true;
    for (uint32_t s = 0; s < 3; ++s) palms_.push_back(store(makePalm(101 + s * 17)));
    for (uint32_t s = 0; s < 3; ++s) bushes_.push_back(store(makeBush(211 + s * 13)));
    for (uint32_t s = 0; s < 4; ++s)
        rocks_.push_back(store(rock({1.0f, 0.75f, 0.9f}, 31 + s * 7, kRock * (0.9f + 0.08f * s))));
    for (uint32_t s = 0; s < 3; ++s) ruins_.push_back(store(makeRuin(401 + s)));

    buildSea();
    buildMesa();
    buildSkyIslands();
    buildHoops();
    buildLandmarks();
    buildClouds();
}

void World::buildSea() {
    Material water;
    water.kind = ShadeKind::Water;
    place(store(grid(1600.0f, 1600.0f, 40, 40, {0.05f, 0.38f, 0.44f})), translate({0, 0, -150.0f}), water);
}

void World::buildMesa() {
    using namespace timeline;
    const float top = kMesaTop;
    Rng rng(7);

    // The launch mesa. Its front edge is at z = 0, right under the ramp.
    place(store(makeMesa(top, 22.0f, 46.0f, 5, 18)), translate({0, 0, 45.0f}));

    // Stone path and wooden launch ramp, baked into one mesh.
    Mesh path;
    for (float z = 66.0f; z > kRampLength + 1.0f; z -= 3.0f) {
        Mat4 xf = translate({rng.range(-0.12f, 0.12f), top + 0.075f, z - 1.5f}) * rotateY(rng.range(-0.04f, 0.04f));
        path.append(box({1.6f, 0.075f, 1.4f}, kSandstone * rng.range(0.88f, 1.06f)), xf);
    }
    const float rampAngle = std::atan2(kRampHeight, kRampLength);
    const float rampLen = std::sqrt(kRampLength * kRampLength + kRampHeight * kRampHeight);
    Mat4 rampXf = translate({0, kPathTop + kRampHeight * 0.5f - 0.08f, kRampLength * 0.5f}) * rotateX(rampAngle);
    path.append(box({1.6f, 0.08f, rampLen * 0.5f + 0.4f}, kWood), rampXf);
    for (float side : {-1.0f, 1.0f}) {
        path.append(box({0.09f, 0.14f, rampLen * 0.5f + 0.4f}, {1.0f, 0.83f, 0.25f}),
                    rampXf * translate({side * 1.6f, 0.06f, 0}));
        path.append(box({0.14f, 0.75f, 0.14f}, kWood * 0.8f), translate({side * 1.3f, top + 0.6f, 1.0f}));
    }
    place(store(std::move(path)), Mat4::identity());

    // Arch that marks the jump, with a string of pennants.
    Mesh arch;
    for (float side : {-1.0f, 1.0f}) {
        arch.append(box({0.55f, 3.2f, 0.55f}, kSandstone), translate({side * 3.4f, 3.2f, 0}));
        arch.append(box({0.72f, 0.2f, 0.72f}, kSandstone * 0.9f), translate({side * 3.4f, 6.6f, 0}));
    }
    arch.append(box({4.4f, 0.4f, 0.62f}, kSandstone * 1.04f), translate({0, 7.2f, 0}));
    arch.append(box({1.0f, 0.3f, 0.66f}, {0.2f, 0.72f, 0.7f}), translate({0, 7.2f, 0}));
    place(store(std::move(arch)), translate({0, top, 12.0f}));
    Mesh pennants;
    const Vec3 flagColors[] = {{0.96f, 0.42f, 0.36f}, {0.2f, 0.78f, 0.74f}, {1.0f, 0.83f, 0.25f}};
    for (int i = 0; i < 9; ++i) {
        float x = -2.6f + 0.65f * i, y = 6.75f - 0.25f * std::sin(kPi * i / 8.0f);
        pennants.addFlatTriangle({x - 0.28f, y, 0}, {x + 0.28f, y, 0}, {x, y - 0.75f, 0}, flagColors[i % 3], {0, 0, 1});
    }
    place(store(std::move(pennants)), translate({0, top, 12.0f}), foliage_).swayAmount = 0.05f;

    // Grass patches baked together (they never move).
    Mesh patches;
    for (int i = 0; i < 26; ++i) {
        float x = rng.range(3.5f, 17.0f) * (i % 2 ? 1.0f : -1.0f), z = rng.range(4.0f, 82.0f);
        patches.append(ellipsoid({rng.range(1.5f, 3.6f), 0.14f, rng.range(1.5f, 3.6f)}, 9, 4,
                                 kGrassDark * rng.range(0.9f, 1.15f)),
                       translate({x, top, z}));
    }
    place(store(std::move(patches)), Mat4::identity());

    // Palms, bushes and boulders along the path (instances of shared meshes).
    auto onTop = [&](float minX, float maxX) {
        float side = rng.next() < 0.5f ? -1.0f : 1.0f;
        float z = rng.range(3.0f, 80.0f);
        // Stay inside the plateau, which narrows towards both ends.
        float limit = 20.0f * std::sqrt(std::max(0.05f, 1.0f - (z - 45.0f) * (z - 45.0f) / (44.0f * 44.0f)));
        return Vec3{side * std::min(rng.range(minX, maxX), limit * 0.85f), top, z};
    };
    for (int i = 0; i < 12; ++i) {
        Vec3 p = onTop(3.6f, 15.0f);
        Instance& palm = place(palms_[i % 3], translate(p) * rotateY(rng.range(0, kTwoPi)) * scale(rng.range(0.85f, 1.2f)),
                               foliage_);
        palm.swayAmount = 0.035f;
        palm.swayPhase = rng.range(0, kTwoPi);
    }
    for (int i = 0; i < 12; ++i)
        place(bushes_[i % 3], translate(onTop(2.8f, 16.0f)) * rotateY(rng.range(0, kTwoPi)) * scale(rng.range(0.8f, 1.4f)));
    for (int i = 0; i < 12; ++i)
        place(rocks_[i % 4], translate(onTop(2.9f, 17.0f)) * rotateY(rng.range(0, kTwoPi)) * scale(rng.range(0.5f, 1.5f)));
    for (int i = 0; i < 4; ++i)
        place(ruins_[i % 3], translate(onTop(4.5f, 14.0f)) * rotateY(rng.range(0, kTwoPi)) * scale(rng.range(0.9f, 1.4f)));
}

void World::buildSkyIslands() {
    struct Islet {
        Vec3 pos;
        float radius;
    };
    // All islets keep a safe distance from the fall path (x close to 0).
    const Islet islets[] = {{{-24, 96, -18}, 6.0f},  {{25, 84, -34}, 7.0f},   {{-27, 62, -52}, 6.0f},
                            {{26, 44, -70}, 7.5f},   {{-30, 30, -92}, 6.0f},  {{34, 108, -4}, 5.0f},
                            {{-50, 80, -80}, 9.0f},  {{54, 60, -120}, 10.0f}, {{-44, 112, 4}, 6.5f}};
    const Mesh* shapes[2] = {store(makeIslet(61)), store(makeIslet(67))};
    Rng rng(19);
    int index = 0;
    for (const Islet& islet : islets) {
        const float amount = 0.35f, phase = rng.range(0, kTwoPi);
        Mat4 base = translate(islet.pos) * rotateY(rng.range(0, kTwoPi));
        auto add = [&](const Mesh* mesh, const Mat4& local, const Material& mat = Material{}) -> Instance& {
            Instance& inst = place(mesh, base * local, mat);
            inst.floatAmount = amount;
            inst.floatPhase = phase;
            return inst;
        };
        add(shapes[index % 2], scale(islet.radius));
        const float r = islet.radius;
        Instance& palm = add(palms_[index % 3], translate({0.3f * r, 0, -0.2f * r}) * scale(0.9f), foliage_);
        palm.swayAmount = 0.04f;
        palm.swayPhase = phase;
        if (r > 6.5f) {
            Instance& palm2 = add(palms_[(index + 1) % 3], translate({-0.45f * r, 0, 0.3f * r}) * scale(0.75f), foliage_);
            palm2.swayAmount = 0.04f;
            palm2.swayPhase = phase + 1.0f;
        }
        add(bushes_[index % 3], translate({-0.3f * r, 0, -0.4f * r}));
        add(rocks_[index % 4], translate({0.1f * r, 0.2f, 0.5f * r}) * scale(0.9f));
        if (index % 2 == 0) add(ruins_[index % 3], translate({-0.1f * r, 0, 0.05f * r}) * scale(1.3f));
        ++index;
    }
}

void World::buildHoops() {
    // One hoop per trick section, centered on the fall path and facing it.
    const Mesh* hoop = store(makeHoop());
    Material gold;
    gold.specular = 0.6f;
    gold.shininess = 30.0f;
    gold.emissive = 0.25f;
    for (float t : timeline::hoopTimes()) {
        Vec3 p = timeline::pathPosition(t);
        Vec3 dir = normalize(timeline::pathPosition(t + 0.05f) - timeline::pathPosition(t - 0.05f));
        place(hoop, alignY(dir, p), gold);
    }
}

void World::buildLandmarks() {
    Rng rng(43);

    // Rock stacks rising from the sea, clear of the landing lane.
    struct Stack {
        Vec3 pos;
        float height, radius;
    };
    const Stack stacks[] = {{{-15, 0, -72}, 9, 3},    {{17, 0, -122}, 14, 4},  {{-23, 0, -165}, 8, 3.5f},
                            {{31, 0, -58}, 18, 5},    {{-41, 0, -112}, 22, 6}, {{15, 0, -222}, 10, 3.5f},
                            {{-18, 0, -250}, 15, 4.5f}, {{48, 0, -170}, 12, 4}};
    uint32_t seed = 500;
    for (const Stack& s : stacks) {
        Mesh m = loft({{s.height, s.radius * 0.5f, s.radius * 0.5f},
                       {s.height * 0.7f, s.radius * 0.8f, s.radius * 0.8f},
                       {s.height * 0.3f, s.radius, s.radius},
                       {-2.0f, s.radius * 1.25f, s.radius * 1.25f}},
                      9, seed++, 0.12f, [](int k) { return kStrata[(k + 3) % 7]; }, kGrass);
        place(store(std::move(m)), translate(s.pos));
        place(bushes_[seed % 3], translate(s.pos + Vec3{0, s.height - 0.1f, 0}) * scale(s.radius * 0.3f));
    }

    // Distant mesas for the skyline.
    const Stack mesas[] = {{{-170, 0, -140}, 85, 30}, {{190, 0, -60}, 110, 36}, {{135, 0, -330}, 70, 28},
                           {{-125, 0, -390}, 95, 34}, {{-230, 0, 90}, 100, 40}};
    for (const Stack& s : mesas) {
        place(store(makeMesa(s.height, s.radius, s.radius * 1.3f, seed++, 14)), translate(s.pos));
        for (int i = 0; i < 3; ++i) {
            Vec3 p = s.pos + Vec3{rng.range(-0.5f, 0.5f) * s.radius, s.height, rng.range(-0.5f, 0.5f) * s.radius};
            place(palms_[i % 3], translate(p) * scale(2.2f), foliage_);
        }
    }

    // Lighthouse on a small rocky islet, straight ahead of the final run.
    const Vec3 lighthousePos{26, 0, -300};
    place(store(loft({{3.0f, 8, 8}, {1.6f, 11, 11}, {-2.0f, 14, 14}}, 11, 77, 0.1f,
                     [](int k) { return kStrata[(k + 4) % 7]; }, kGrass)),
          translate(lighthousePos));
    Mesh tower;
    const Vec3 white{0.96f, 0.95f, 0.92f}, red{0.88f, 0.24f, 0.2f};
    tower.append(cylinder(2.2f, 1.5f, 16.0f, 14, white), Mat4::identity());
    tower.append(cylinder(2.07f, 1.97f, 2.2f, 14, red, false), translate({0, 4.0f, 0}));
    tower.append(cylinder(1.80f, 1.71f, 2.2f, 14, red, false), translate({0, 10.0f, 0}));
    tower.append(cylinder(2.1f, 2.1f, 0.3f, 14, {0.3f, 0.3f, 0.34f}), translate({0, 16.0f, 0}));
    tower.append(cylinder(1.45f, 0.0f, 1.6f, 14, red), translate({0, 18.1f, 0}));
    tower.append(box({0.5f, 0.9f, 0.1f}, {0.35f, 0.24f, 0.16f}), translate({0, 0.9f, 2.15f}));
    place(store(std::move(tower)), translate(lighthousePos + Vec3{0, 3.0f, 0}));
    Material lamp;
    lamp.emissive = 1.0f;
    place(store(cylinder(1.0f, 1.0f, 1.8f, 12, {1.0f, 0.93f, 0.55f})), translate(lighthousePos + Vec3{0, 19.3f, 0}), lamp);
    place(palms_[1], translate(lighthousePos + Vec3{5.0f, 2.6f, 2.0f}), foliage_).swayAmount = 0.04f;

    // Sailboats (hull and sails are separate so the sails can be double-sided).
    Mesh hull = loft({{0.7f, 1.0f, 3.0f}, {0.1f, 0.85f, 2.6f}, {-0.5f, 0.3f, 1.9f}}, 10, 3, 0.0f,
                     [](int k) { return k == 0 ? Vec3{0.95f, 0.95f, 0.92f} : Vec3{0.15f, 0.4f, 0.6f}; }, kWood);
    hull.append(cylinder(0.07f, 0.05f, 6.5f, 6, kWood * 0.7f), translate({0, 0.7f, -0.3f}));
    Mesh sails;
    sails.addFlatTriangle({0.03f, 1.3f, -0.2f}, {0.03f, 7.0f, -0.3f}, {0.03f, 1.3f, 2.6f}, {0.98f, 0.97f, 0.93f}, {1, 0, 0});
    sails.addFlatTriangle({0.03f, 1.2f, -0.5f}, {0.03f, 6.4f, -0.36f}, {0.03f, 1.0f, -2.8f}, {0.98f, 0.55f, 0.42f}, {1, 0, 0});
    const Mesh* hullMesh = store(std::move(hull));
    const Mesh* sailMesh = store(std::move(sails));
    const Vec3 boats[] = {{-46, 0, -142}, {62, 0, -225}, {-72, 0, -44}, {-30, 0, -300}};
    for (const Vec3& b : boats) {
        Mat4 base = translate(b) * rotateY(rng.range(0, kTwoPi)) * scale(1.5f);
        float phase = rng.range(0, kTwoPi);
        for (const Mesh* mesh : {hullMesh, sailMesh}) {
            Instance& inst = place(mesh, base, mesh == sailMesh ? foliage_ : Material{});
            inst.floatAmount = 0.2f;
            inst.floatPhase = phase;
            inst.swayAmount = 0.05f;
            inst.swayPhase = phase;
        }
    }

    // Buoys marking a lane on the water: they give a sense of speed.
    const Mesh* buoy = store(makeBuoy());
    for (int i = 0; i < 7; ++i)
        for (float side : {-1.0f, 1.0f}) {
            Instance& inst = place(buoy, translate({side * 7.0f, 0, -112.0f - 26.0f * i}));
            inst.floatAmount = 0.15f;
            inst.floatPhase = rng.range(0, kTwoPi);
            inst.swayAmount = 0.09f;
            inst.swayPhase = inst.floatPhase;
        }
}

void World::buildClouds() {
    const Mesh* shapes[3] = {store(makeCloud(900)), store(makeCloud(901)), store(makeCloud(902))};
    Material cloud;
    cloud.emissive = 0.55f;
    Rng rng(88);
    struct Cloud {
        Vec3 pos;
        float size;
    };
    const Cloud nearClouds[] = {{{-42, 100, -40}, 1.2f}, {{47, 72, -62}, 1.4f}, {{-58, 48, -112}, 1.5f},
                                {{40, 121, 34}, 1.0f},   {{66, 38, -24}, 1.3f}, {{-70, 128, -70}, 1.6f}};
    int index = 0;
    for (const Cloud& c : nearClouds) {
        Instance& inst = place(shapes[index++ % 3], translate(c.pos) * rotateY(rng.range(0, kTwoPi)) * scale(c.size), cloud);
        inst.floatAmount = 0.6f;
        inst.floatPhase = rng.range(0, kTwoPi);
    }
    for (int i = 0; i < 16; ++i) {
        float a = kTwoPi * i / 16.0f + rng.range(-0.15f, 0.15f), d = rng.range(220.0f, 520.0f);
        Vec3 p{std::cos(a) * d, rng.range(50.0f, 200.0f), -100.0f + std::sin(a) * d};
        place(shapes[index++ % 3], translate(p) * rotateY(rng.range(0, kTwoPi)) * scale(rng.range(3.0f, 7.0f)), cloud);
    }
}

void World::emit(std::vector<DrawCmd>& out, float t) const {
    for (const Instance& inst : instances_) {
        Mat4 model = inst.base;
        if (inst.swayAmount != 0.0f) {
            model = model * rotateZ(std::sin(t * 1.3f + inst.swayPhase) * inst.swayAmount) *
                    rotateX(std::cos(t * 1.1f + inst.swayPhase) * inst.swayAmount * 0.7f);
        }
        if (inst.floatAmount != 0.0f) {
            model = translate({0, std::sin(t * 0.9f + inst.floatPhase) * inst.floatAmount, 0}) * model;
        }
        out.push_back({inst.mesh, model, inst.material});
    }
}

}  // namespace tr
