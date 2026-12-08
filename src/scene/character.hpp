// character.hpp - "Brinco", an original tree-frog rider on a hover board.
// The model is assembled from procedural primitives; arms and legs are posed
// every frame with analytic two-bone inverse kinematics.
#pragma once

#include <vector>

#include "anim/timeline.hpp"
#include "render/material.hpp"

namespace tr {

class Character {
public:
    Character();

    // Appends the draw commands for the rider and the board.
    void emit(std::vector<DrawCmd>& out, const RiderState& rider, float time) const;

    // World-space positions of the two thruster nozzles (particle emitters).
    static Vec3 thrusterPosition(const RiderState& rider, int side);

private:
    void emitLimb(std::vector<DrawCmd>& out, const Vec3& root, const Vec3& target, const Vec3& pole, float len1,
                  float len2, float radius, Vec3* jointOut, Vec3* endOut) const;

    Mesh board_, boardGlow_, torso_, head_, eyes_, segment_, joint_, hand_, foot_, scarfTail_, shadow_;
    Material skin_, glossy_, glow_, boardMat_, shadowMat_;
};

}  // namespace tr
