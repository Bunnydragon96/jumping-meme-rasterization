// world.hpp - The environment: a sea-cliff mesa, floating islets, hoops,
// palms, ruins, clouds, a lighthouse, sailboats, buoys and the sea itself.
// All of it is generated procedurally at start-up from a fixed seed.
#pragma once

#include <memory>
#include <vector>

#include "render/material.hpp"

namespace tr {

class World {
public:
    World();

    // Appends one draw command per object instance, animated for time `t`.
    void emit(std::vector<DrawCmd>& out, float t) const;

    size_t instanceCount() const { return instances_.size(); }
    size_t triangleCount() const;

private:
    struct Instance {
        const Mesh* mesh = nullptr;
        Mat4 base = Mat4::identity();
        Material material;
        float floatAmount = 0.0f, floatPhase = 0.0f;  // vertical bobbing
        float swayAmount = 0.0f, swayPhase = 0.0f;    // rotation around the base (radians)
    };

    const Mesh* store(Mesh mesh);
    Instance& place(const Mesh* mesh, const Mat4& base, const Material& material = Material{});

    void buildMesa();
    void buildSea();
    void buildSkyIslands();
    void buildHoops();
    void buildClouds();
    void buildLandmarks();

    std::vector<std::unique_ptr<Mesh>> meshes_;
    std::vector<Instance> instances_;
    std::vector<const Mesh*> palms_, bushes_, rocks_, ruins_;
    Material foliage_;  // double-sided material for leaves
};

}  // namespace tr
