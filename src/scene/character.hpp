// character.hpp - The two selectable riders: "Brinco" (a tree frog) and
// "Voltio" (a small robot). Both are original designs made of predefined
// .obj parts (assets/models/personajes/<id>/). They share one skeleton: every
// frame the parts are placed with model matrices, and arms and legs are
// posed with analytic two-bone inverse kinematics.
#pragma once

#include <string>
#include <vector>

#include "anim/timeline.hpp"
#include "render/material.hpp"
#include "scene/model_library.hpp"

namespace tr {

// Everything that makes one rider different from the other.
struct CharacterSpec {
    std::string id;           // folder in assets/models/personajes
    std::string name;         // shown on the selection screen (A-Z only)
    std::string description;  // one line for the selection screen
    float armRadius = 0.058f, legRadius = 0.072f;
    Material skin, eyes, board;
    Vec3 trailColor{0.40f, 0.95f, 1.0f};  // thruster particles

    // Accessory with secondary motion (scarf tails, antenna...). The model is
    // placed at `attach` on the torso or the head and then rotated by
    // rotateY(yaw) * rotateX(pitch) * rotateZ(roll), each angle oscillating.
    struct Accessory {
        Vec3 attach;
        bool onHead = false;
        float yaw = 0, yawAmp = 0, pitch = 0, pitchAmp = 0, roll = 0, rollAmp = 0;  // degrees
        float freq = 13.0f, phase = 0.0f;
    };
    std::vector<Accessory> accessories;
};

// The riders that can be chosen, in selection-screen order.
const std::vector<CharacterSpec>& characterRoster();

// Index of a rider by id ("brinco", "voltio"), or -1.
int findCharacter(const std::string& id);

class Character {
public:
    Character(ModelLibrary& models, const CharacterSpec& spec);

    // Appends the draw commands for the rider and the board.
    void emit(std::vector<DrawCmd>& out, const RiderState& rider, float time) const;

    const CharacterSpec& spec() const { return spec_; }

    // World-space positions of the two thruster nozzles (particle emitters).
    static Vec3 thrusterPosition(const RiderState& rider, int side);

private:
    void emitLimb(std::vector<DrawCmd>& out, const Vec3& root, const Vec3& target, const Vec3& pole, float len1,
                  float len2, float radius, Vec3* jointOut, Vec3* endOut) const;

    CharacterSpec spec_;
    const Mesh *board_, *boardGlow_, *torso_, *head_, *eyes_, *segment_, *joint_, *hand_, *foot_, *accessory_, *shadow_;
    Material glow_, shadowMat_;
};

}  // namespace tr
