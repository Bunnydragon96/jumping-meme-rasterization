// scene.hpp - Owns the model library, the world, the selectable characters
// and the particles, and turns a point in time into everything the renderer
// needs for one frame.
#pragma once

#include <vector>

#include "anim/timeline.hpp"
#include "render/material.hpp"
#include "scene/camera.hpp"
#include "scene/character.hpp"
#include "scene/model_library.hpp"
#include "scene/particles.hpp"
#include "scene/world.hpp"

namespace tr {

class Scene {
public:
    Scene();

    // Returns to the start of the animation (clears particles).
    void reset();

    // Advances the simulation from the previous time to `time`. Calling it
    // with the same time twice (paused) changes nothing.
    void update(float time);

    // Builds the draw list and the frame constants for the current time.
    void build(std::vector<DrawCmd>& cmds, FrameUniforms& uniforms, const CameraRig& camera, int width, int height);

    float time() const { return time_; }
    const RiderState& rider() const { return rider_; }
    const ParticleSystem& particles() const { return particles_; }
    const World& world() const { return world_; }

    // Selected rider (index into characterRoster()).
    void setCharacter(int index);
    int characterIndex() const { return active_; }
    const Character& character() const { return characters_[size_t(active_)]; }
    const ModelLibrary& models() const { return models_; }

    // Extra time for the rider's idle motion (breathing, accessories). The
    // selection screen uses it to keep the rider alive while time stays at 0.
    float characterClock = 0.0f;

private:
    void emitParticles(float t0, float t1, float dt);
    void burst(const Vec3& center, const Vec3& carry, int count, float speed);

    ModelLibrary models_;  // must be declared first: the others use its meshes
    World world_;
    std::vector<Character> characters_;
    int active_ = 0;
    ParticleSystem particles_;
    RiderState rider_;
    Rng rng_{2026};
    float time_ = 0.0f;
    float trailCarry_ = 0.0f, dustCarry_ = 0.0f, wakeCarry_ = 0.0f;
    Vec3 camRight_{1, 0, 0}, camUp_{0, 1, 0};  // camera basis of the last frame
};

}  // namespace tr
