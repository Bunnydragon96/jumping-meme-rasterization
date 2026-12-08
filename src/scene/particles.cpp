#include "scene/particles.hpp"

namespace tr {

void ParticleSystem::update(float dt) {
    if (dt <= 0.0f) return;
    size_t alive = 0;
    for (size_t i = 0; i < particles_.size(); ++i) {
        Particle p = particles_[i];
        p.life += dt;
        if (p.life >= p.maxLife) continue;
        p.vel.y -= p.gravity * dt;
        p.vel *= std::max(0.0f, 1.0f - p.drag * dt);
        p.pos += p.vel * dt;
        if (p.pos.y < p.floorY) {
            p.pos.y = p.floorY;
            p.vel = Vec3{p.vel.x * 0.5f, 0.0f, p.vel.z * 0.5f};
        }
        p.size = std::max(0.0f, p.size + p.growth * dt);
        particles_[alive++] = p;  // compact in place, preserving order
    }
    particles_.resize(alive);
}

}  // namespace tr
