#include "scene/scene.hpp"

namespace tr {

namespace {

const Vec3 kSparkPalette[] = {{1.0f, 0.85f, 0.30f}, {0.30f, 0.95f, 0.85f}, {1.0f, 0.50f, 0.45f}};
const Vec3 kFoam{0.95f, 0.98f, 1.0f};

// True when the event time lies in the interval (t0, t1].
bool crossed(float eventTime, float t0, float t1) { return eventTime > t0 && eventTime <= t1; }

}  // namespace

Scene::Scene() : world_(models_) {
    for (const CharacterSpec& spec : characterRoster()) characters_.emplace_back(models_, spec);
    reset();
}

void Scene::setCharacter(int index) {
    if (index < 0 || index >= int(characters_.size())) return;
    active_ = index;
}

void Scene::reset() {
    time_ = 0.0f;
    particles_.clear();
    rng_ = Rng(2026);
    trailCarry_ = dustCarry_ = wakeCarry_ = 0.0f;
    rider_ = timeline::evaluate(0.0f);
}

void Scene::update(float time) {
    if (time < time_) reset();
    float dt = time - time_;
    RiderState next = timeline::evaluate(time);
    if (dt > 0.0f) {
        float previous = time_;
        rider_ = next;
        emitParticles(previous, time, dt);
        particles_.update(dt);
    }
    rider_ = next;
    time_ = time;
}

void Scene::burst(const Vec3& center, const Vec3& carry, int count, float speed) {
    // A ring of sparkles that expands in the plane facing the camera.
    for (int i = 0; i < count; ++i) {
        float a = kTwoPi * (float(i) + rng_.next()) / float(count);
        Vec3 dir = camRight_ * std::cos(a) + camUp_ * std::sin(a);
        bool inner = i % 3 == 0;
        Particle p;
        p.pos = center + dir * 0.4f;
        p.vel = dir * (speed * (inner ? 0.45f : 1.0f) * rng_.range(0.85f, 1.1f)) + carry;
        p.color = kSparkPalette[i % 3];
        p.size = inner ? rng_.range(0.10f, 0.15f) : rng_.range(0.17f, 0.26f);
        p.maxLife = rng_.range(0.7f, 1.05f);
        p.drag = 2.2f;
        p.shape = ParticleShape::Diamond;
        p.blend = ParticleBlend::Additive;
        particles_.emit(p);
    }
}

void Scene::emitParticles(float t0, float t1, float dt) {
    const RiderState& r = rider_;
    const Vec3 center = r.position + Vec3{0, 0.6f, 0};

    // ---- One-shot events ----
    for (float t : timeline::trickTimes())
        if (crossed(t, t0, t1)) burst(center, r.velocity * 0.85f, 48, 7.0f);
    for (float t : timeline::hoopTimes())
        if (crossed(t, t0, t1)) burst(center, r.velocity * 0.3f, 36, 9.0f);

    if (crossed(timeline::kSplashTime, t0, t1)) {
        const Vec3 hit{r.position.x, 0.08f, r.position.z};
        for (int i = 0; i < 170; ++i) {  // water column
            float a = rng_.range(0, kTwoPi), rad = rng_.range(0.15f, 1.0f);
            Particle p;
            p.pos = hit + Vec3{std::cos(a) * 0.5f, 0, std::sin(a) * 0.5f};
            p.vel = {std::cos(a) * rad * 5.0f, rng_.range(5.0f, 13.0f), std::sin(a) * rad * 5.0f};
            p.color = kFoam;
            p.size = rng_.range(0.16f, 0.40f);
            p.maxLife = rng_.range(1.1f, 1.9f);
            p.gravity = 20.0f;
            p.floorY = 0.03f;
            p.alpha = 0.9f;
            particles_.emit(p);
        }
        for (int i = 0; i < 90; ++i) {  // ring racing outwards over the surface
            float a = kTwoPi * float(i) / 90.0f;
            Particle p;
            p.pos = hit + Vec3{std::cos(a), 0, std::sin(a)} * 0.8f;
            p.vel = {std::cos(a) * 8.0f, 1.2f, std::sin(a) * 8.0f};
            p.color = kFoam;
            p.size = 0.3f;
            p.growth = 0.35f;
            p.maxLife = rng_.range(1.2f, 1.6f);
            p.gravity = 6.0f;
            p.drag = 1.5f;
            p.floorY = 0.03f;
            p.alpha = 0.7f;
            particles_.emit(p);
        }
        for (int i = 0; i < 24; ++i) {  // mist
            Particle p;
            p.pos = hit + Vec3{rng_.range(-1.5f, 1.5f), rng_.range(0.2f, 1.2f), rng_.range(-1.5f, 1.5f)};
            p.vel = {rng_.range(-1.0f, 1.0f), rng_.range(1.0f, 3.0f), rng_.range(-1.0f, 1.0f)};
            p.color = kFoam;
            p.size = 0.9f;
            p.growth = 1.4f;
            p.maxLife = rng_.range(0.9f, 1.4f);
            p.alpha = 0.22f;
            particles_.emit(p);
        }
    }

    // ---- Continuous emitters (rates in particles per second) ----
    const float speed = length(r.velocity);

    trailCarry_ += 90.0f * dt;
    for (int side = -1; trailCarry_ >= 1.0f; trailCarry_ -= 1.0f, side = -side) {
        Particle p;
        p.pos = Character::thrusterPosition(r, side);
        p.vel = r.board.dir({0, 0, 1}) * 2.5f + r.velocity * 0.6f +
                Vec3{rng_.range(-0.4f, 0.4f), rng_.range(-0.4f, 0.4f), rng_.range(-0.4f, 0.4f)};
        p.color = character().spec().trailColor;
        p.size = 0.09f;
        p.growth = -0.10f;
        p.maxLife = rng_.range(0.3f, 0.45f);
        p.blend = ParticleBlend::Additive;
        particles_.emit(p);
    }

    if (r.onMesa) {
        dustCarry_ += 40.0f * dt;
        for (; dustCarry_ >= 1.0f; dustCarry_ -= 1.0f) {
            Particle p;
            p.pos = r.position + Vec3{rng_.range(-0.4f, 0.4f), -0.36f, 0.6f};
            p.vel = {rng_.range(-0.6f, 0.6f), rng_.range(0.5f, 1.2f), 1.5f};
            p.color = {0.86f, 0.79f, 0.63f};
            p.size = 0.10f;
            p.growth = 0.35f;
            p.maxLife = rng_.range(0.4f, 0.7f);
            p.alpha = 0.22f;
            particles_.emit(p);
        }
    }

    if (r.onWater && t1 > timeline::kSplashTime + 0.15f) {
        wakeCarry_ += 150.0f * dt * saturate(speed / 12.0f + 0.2f);
        for (int n = 0; wakeCarry_ >= 1.0f; wakeCarry_ -= 1.0f, ++n) {
            float side = n % 2 ? 1.0f : -1.0f;
            Particle p;
            p.color = kFoam;
            p.floorY = 0.03f;
            if (n % 3 == 0) {  // flat foam left behind on the surface
                p.pos = {r.position.x + rng_.range(-0.5f, 0.5f), 0.05f, r.position.z + 0.9f};
                p.vel = {side * 0.6f, 0, 0};
                p.size = 0.16f;
                p.growth = 0.22f;
                p.maxLife = rng_.range(1.2f, 2.0f);
                p.alpha = 0.38f;
            } else {  // spray thrown to the sides
                p.pos = r.position + Vec3{side * 0.4f, -0.22f, 0.5f};
                p.vel = Vec3{side * rng_.range(1.5f, 3.5f), rng_.range(1.5f, 4.0f), rng_.range(1.0f, 3.0f)} +
                        r.velocity * 0.35f;
                p.size = rng_.range(0.07f, 0.14f);
                p.maxLife = rng_.range(0.6f, 1.0f);
                p.gravity = 12.0f;
                p.alpha = 0.85f;
            }
            particles_.emit(p);
        }
    }
}

void Scene::build(std::vector<DrawCmd>& cmds, FrameUniforms& u, const CameraRig& camera, int width, int height) {
    cmds.clear();
    world_.emit(cmds, time_);
    character().emit(cmds, rider_, time_ + characterClock);

    // Lighting: a warm afternoon sun over a hazy tropical sea.
    u.sunDir = normalize(Vec3{0.42f, 0.78f, 0.46f});
    u.sunColor = {0.86f, 0.81f, 0.70f};
    u.skyAmbient = {0.42f, 0.48f, 0.56f};
    u.groundAmbient = {0.25f, 0.24f, 0.21f};
    u.skyZenith = {0.20f, 0.50f, 0.90f};
    u.skyHorizon = {0.78f, 0.90f, 0.94f};
    u.fogDensity = 0.0035f;
    u.time = time_;

    CameraShot shot = timeline::camera(time_, rider_);
    bool overMesa = shot.target.z > -8.0f && shot.target.y > 110.0f;
    camera.apply(shot, overMesa ? timeline::kPathTop + 0.35f : 0.35f, width, height, u);
    camRight_ = u.camRight;
    camUp_ = u.camUp;
}

}  // namespace tr
