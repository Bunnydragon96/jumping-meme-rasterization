// particles.hpp - CPU particle simulation (sparks, dust, foam, splashes).
#pragma once

#include <cstdint>
#include <vector>

#include "core/math.hpp"

namespace tr {

enum class ParticleShape : uint8_t { Soft, Diamond };
enum class ParticleBlend : uint8_t { Alpha, Additive };

struct Particle {
    Vec3 pos, vel;
    Vec3 color;
    float size = 0.1f;      // world-space radius
    float growth = 0.0f;    // radius change per second
    float life = 0.0f, maxLife = 1.0f;
    float gravity = 0.0f;   // downward acceleration
    float drag = 0.0f;      // velocity damping per second
    float floorY = -1e9f;   // particles stop falling at this height
    float alpha = 1.0f;
    ParticleShape shape = ParticleShape::Soft;
    ParticleBlend blend = ParticleBlend::Alpha;
};

class ParticleSystem {
public:
    void clear() { particles_.clear(); }
    void emit(const Particle& p) {
        if (particles_.size() < kMaxParticles) particles_.push_back(p);
    }
    void update(float dt);
    const std::vector<Particle>& particles() const { return particles_; }

private:
    static constexpr size_t kMaxParticles = 4000;
    std::vector<Particle> particles_;
};

}  // namespace tr
