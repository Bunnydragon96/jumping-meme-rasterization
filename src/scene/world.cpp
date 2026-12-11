#include "scene/world.hpp"

#include "anim/timeline.hpp"

namespace tr {

namespace {

// Affine matrix whose +Y axis points along `dir` (used to face the hoops
// along the fall path).
Mat4 alignY(const Vec3& dir, const Vec3& origin) {
    Vec3 ref = std::fabs(dir.y) < 0.9f ? Vec3{0, 1, 0} : Vec3{1, 0, 0};
    Vec3 x = normalize(cross(dir, ref));
    return fromBasis(x, dir, cross(x, dir), origin);
}

Material tinted(Material m, float factor) {
    m.tint = Vec3(factor);
    return m;
}

}  // namespace

// Every object of the scenery is a predefined model (assets/models/escenario).
// This file only decides WHERE each copy goes: each placement is a model
// matrix M = T * R * S (translate, then rotate, then scale), applied to the
// model's vertices by the rasterizer.

World::World(ModelLibrary& models) : models_(models) {
    foliage_.doubleSided = true;
    for (int s = 1; s <= 3; ++s) palms_.push_back(&model("palma_" + std::to_string(s)));
    for (int s = 1; s <= 3; ++s) bushes_.push_back(&model("arbusto_" + std::to_string(s)));
    for (int s = 1; s <= 4; ++s) rocks_.push_back(&model("roca_" + std::to_string(s)));
    for (int s = 1; s <= 3; ++s) ruins_.push_back(&model("ruina_" + std::to_string(s)));

    buildSea();
    buildMesa();
    buildSkyIslands();
    buildHoops();
    buildLandmarks();
    buildClouds();
}

const Mesh& World::model(const std::string& name) { return models_.get("escenario/" + name); }

World::Instance& World::place(const Mesh& mesh, const Mat4& base, const Material& material) {
    Instance inst;
    inst.mesh = &mesh;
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

void World::buildSea() {
    // A 1 x 1 m grid scaled to 1600 x 1600 m (the height axis keeps scale 1).
    Material water;
    water.kind = ShadeKind::Water;
    place(model("mar"), translate({0, 0, -150.0f}) * scale({1600.0f, 1.0f, 1600.0f}), water);
}

void World::buildMesa() {
    using namespace timeline;
    const float top = kMesaTop;
    Rng rng(7);

    // The launch mesa, modeled at full size. Its front edge is at z = 0.
    place(model("meseta"), translate({0, 0, 45.0f}));

    // Stone path: one slab model repeated every 3 m, with a small random
    // shift, a slight turn around Y and a brightness tint per copy.
    const Mesh& slab = model("losa_camino");
    for (float z = 66.0f; z > kRampLength + 1.0f; z -= 3.0f) {
        Mat4 xf = translate({rng.range(-0.12f, 0.12f), top + 0.075f, z - 1.5f}) * rotateY(rng.range(-0.04f, 0.04f));
        place(slab, xf, tinted(Material{}, rng.range(0.88f, 1.06f)));
    }

    // Launch ramp: the model is flat; a rotation around X tilts it to the
    // angle of the jump and a translation puts its middle over the edge.
    const float rampAngle = std::atan2(kRampHeight, kRampLength);
    place(model("rampa"), translate({0, kPathTop + kRampHeight * 0.5f - 0.08f, kRampLength * 0.5f}) * rotateX(rampAngle));
    for (float side : {-1.0f, 1.0f}) place(model("poste"), translate({side * 1.3f, top + 0.6f, 1.0f}));

    // Arch that marks the jump, with a string of pennants.
    place(model("arco"), translate({0, top, 12.0f}));
    place(model("banderines"), translate({0, top, 12.0f}), foliage_).swayAmount = 0.05f;

    // Grass patches: a unit ellipsoid flattened by a non-uniform scale
    // (wide in X and Z, only 0.14 m tall).
    const Mesh& patch = model("parcho_grama");
    for (int i = 0; i < 26; ++i) {
        float x = rng.range(3.5f, 17.0f) * (i % 2 ? 1.0f : -1.0f), z = rng.range(4.0f, 82.0f);
        Vec3 size{rng.range(1.5f, 3.6f), 0.14f, rng.range(1.5f, 3.6f)};
        place(patch, translate({x, top, z}) * scale(size), tinted(Material{}, rng.range(0.9f, 1.15f)));
    }

    // Palms, bushes, boulders and ruins along the path: every copy gets its
    // own position, a random turn around Y and a random uniform scale.
    auto onTop = [&](float minX, float maxX) {
        float side = rng.next() < 0.5f ? -1.0f : 1.0f;
        float z = rng.range(3.0f, 80.0f);
        // Stay inside the plateau, which narrows towards both ends.
        float limit = 20.0f * std::sqrt(std::max(0.05f, 1.0f - (z - 45.0f) * (z - 45.0f) / (44.0f * 44.0f)));
        return Vec3{side * std::min(rng.range(minX, maxX), limit * 0.85f), top, z};
    };
    for (int i = 0; i < 12; ++i) {
        Vec3 p = onTop(3.6f, 15.0f);
        Instance& palm =
            place(*palms_[i % 3], translate(p) * rotateY(rng.range(0, kTwoPi)) * scale(rng.range(0.85f, 1.2f)), foliage_);
        palm.swayAmount = 0.035f;
        palm.swayPhase = rng.range(0, kTwoPi);
    }
    for (int i = 0; i < 12; ++i)
        place(*bushes_[i % 3], translate(onTop(2.8f, 16.0f)) * rotateY(rng.range(0, kTwoPi)) * scale(rng.range(0.8f, 1.4f)));
    for (int i = 0; i < 12; ++i)
        place(*rocks_[i % 4], translate(onTop(2.9f, 17.0f)) * rotateY(rng.range(0, kTwoPi)) * scale(rng.range(0.5f, 1.5f)));
    for (int i = 0; i < 4; ++i)
        place(*ruins_[i % 3], translate(onTop(4.5f, 14.0f)) * rotateY(rng.range(0, kTwoPi)) * scale(rng.range(0.9f, 1.4f)));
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
    const Mesh* shapes[2] = {&model("islote_1"), &model("islote_2")};
    Rng rng(19);
    int index = 0;
    for (const Islet& islet : islets) {
        const float amount = 0.35f, phase = rng.range(0, kTwoPi);
        // Hierarchical transform: the islet's matrix is the parent of the
        // objects that stand on it, so they float and turn together.
        Mat4 base = translate(islet.pos) * rotateY(rng.range(0, kTwoPi));
        auto add = [&](const Mesh& mesh, const Mat4& local, const Material& mat = Material{}) -> Instance& {
            Instance& inst = place(mesh, base * local, mat);
            inst.floatAmount = amount;
            inst.floatPhase = phase;
            return inst;
        };
        add(*shapes[index % 2], scale(islet.radius));  // unit islet scaled to its radius
        const float r = islet.radius;
        Instance& palm = add(*palms_[index % 3], translate({0.3f * r, 0, -0.2f * r}) * scale(0.9f), foliage_);
        palm.swayAmount = 0.04f;
        palm.swayPhase = phase;
        if (r > 6.5f) {
            Instance& palm2 = add(*palms_[(index + 1) % 3], translate({-0.45f * r, 0, 0.3f * r}) * scale(0.75f), foliage_);
            palm2.swayAmount = 0.04f;
            palm2.swayPhase = phase + 1.0f;
        }
        add(*bushes_[index % 3], translate({-0.3f * r, 0, -0.4f * r}));
        add(*rocks_[index % 4], translate({0.1f * r, 0.2f, 0.5f * r}) * scale(0.9f));
        if (index % 2 == 0) add(*ruins_[index % 3], translate({-0.1f * r, 0, 0.05f * r}) * scale(1.3f));
        ++index;
    }
}

void World::buildHoops() {
    // One hoop per trick section. The hoop model lies flat (axis +Y); a
    // rotation turns its axis to the direction of the fall path.
    const Mesh& hoop = model("aro");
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

    // Rock stacks rising from the sea: a unit column scaled to
    // (radius, height, radius), so one model gives eight different stacks.
    struct Stack {
        Vec3 pos;
        float height, radius;
    };
    const Stack stacks[] = {{{-15, 0, -72}, 9, 3},    {{17, 0, -122}, 14, 4},  {{-23, 0, -165}, 8, 3.5f},
                            {{31, 0, -58}, 18, 5},    {{-41, 0, -112}, 22, 6}, {{15, 0, -222}, 10, 3.5f},
                            {{-18, 0, -250}, 15, 4.5f}, {{48, 0, -170}, 12, 4}};
    const Mesh* columns[2] = {&model("columna_roca_1"), &model("columna_roca_2")};
    int n = 0;
    for (const Stack& s : stacks) {
        place(*columns[n % 2], translate(s.pos) * rotateY(rng.range(0, kTwoPi)) * scale({s.radius, s.height, s.radius}));
        place(*bushes_[n % 3], translate(s.pos + Vec3{0, s.height - 0.1f, 0}) * scale(s.radius * 0.3f));
        ++n;
    }

    // Distant mesas for the skyline: unit mesas, stretched per instance.
    const Stack mesas[] = {{{-170, 0, -140}, 85, 30}, {{190, 0, -60}, 110, 36}, {{135, 0, -330}, 70, 28},
                           {{-125, 0, -390}, 95, 34}, {{-230, 0, 90}, 100, 40}};
    const Mesh* farMesas[2] = {&model("meseta_lejana_1"), &model("meseta_lejana_2")};
    n = 0;
    for (const Stack& s : mesas) {
        place(*farMesas[n++ % 2], translate(s.pos) * rotateY(rng.range(0, kTwoPi)) * scale({s.radius, s.height, s.radius * 1.3f}));
        for (int i = 0; i < 3; ++i) {
            Vec3 p = s.pos + Vec3{rng.range(-0.5f, 0.5f) * s.radius, s.height, rng.range(-0.5f, 0.5f) * s.radius};
            place(*palms_[i % 3], translate(p) * scale(2.2f), foliage_);
        }
    }

    // Lighthouse on a small rocky islet, straight ahead of the final run.
    const Vec3 lighthousePos{26, 0, -300};
    place(model("islote_faro"), translate(lighthousePos));
    place(model("faro"), translate(lighthousePos + Vec3{0, 3.0f, 0}));
    Material lamp;
    lamp.emissive = 1.0f;
    place(model("faro_lampara"), translate(lighthousePos + Vec3{0, 19.3f, 0}), lamp);
    place(*palms_[1], translate(lighthousePos + Vec3{5.0f, 2.6f, 2.0f}), foliage_).swayAmount = 0.04f;

    // Sailboats: hull and sails share one matrix (translate, turn, scale 1.5).
    const Mesh& hull = model("velero_casco");
    const Mesh& sails = model("velero_velas");
    const Vec3 boats[] = {{-46, 0, -142}, {62, 0, -225}, {-72, 0, -44}, {-30, 0, -300}};
    for (const Vec3& b : boats) {
        Mat4 base = translate(b) * rotateY(rng.range(0, kTwoPi)) * scale(1.5f);
        float phase = rng.range(0, kTwoPi);
        for (const Mesh* mesh : {&hull, &sails}) {
            Instance& inst = place(*mesh, base, mesh == &sails ? foliage_ : Material{});
            inst.floatAmount = 0.2f;
            inst.floatPhase = phase;
            inst.swayAmount = 0.05f;
            inst.swayPhase = phase;
        }
    }

    // Buoys marking a lane on the water: they give a sense of speed.
    const Mesh& buoy = model("boya");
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
    const Mesh* shapes[3] = {&model("nube_1"), &model("nube_2"), &model("nube_3")};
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
        Instance& inst = place(*shapes[index++ % 3], translate(c.pos) * rotateY(rng.range(0, kTwoPi)) * scale(c.size), cloud);
        inst.floatAmount = 0.6f;
        inst.floatPhase = rng.range(0, kTwoPi);
    }
    for (int i = 0; i < 16; ++i) {
        float a = kTwoPi * i / 16.0f + rng.range(-0.15f, 0.15f), d = rng.range(220.0f, 520.0f);
        Vec3 p{std::cos(a) * d, rng.range(50.0f, 200.0f), -100.0f + std::sin(a) * d};
        place(*shapes[index++ % 3], translate(p) * rotateY(rng.range(0, kTwoPi)) * scale(rng.range(3.0f, 7.0f)), cloud);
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
