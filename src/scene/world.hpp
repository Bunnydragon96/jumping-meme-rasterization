// world.hpp - The environment: a sea-cliff mesa, floating islets, hoops,
// palms, ruins, clouds, a lighthouse, sailboats, buoys and the sea itself.
// Every object is a predefined .obj model (assets/models/escenario); this
// class only places copies of them with translation, rotation and scale.
#pragma once

#include <string>
#include <vector>

#include "render/material.hpp"
#include "scene/model_library.hpp"

namespace tr {

class World {
public:
    explicit World(ModelLibrary& models);

    // Appends one draw command per object instance, animated for time `t`.
    void emit(std::vector<DrawCmd>& out, float t) const;

    size_t instanceCount() const { return instances_.size(); }
    size_t triangleCount() const;

private:
    // One placed copy of a model. `base` is its model matrix (T * R * S).
    struct Instance {
        const Mesh* mesh = nullptr;
        Mat4 base = Mat4::identity();
        Material material;
        float floatAmount = 0.0f, floatPhase = 0.0f;  // vertical bobbing
        float swayAmount = 0.0f, swayPhase = 0.0f;    // rotation around the base (radians)
    };

    const Mesh& model(const std::string& name);
    Instance& place(const Mesh& mesh, const Mat4& base, const Material& material = Material{});

    void buildMesa();
    void buildSea();
    void buildSkyIslands();
    void buildHoops();
    void buildClouds();
    void buildLandmarks();

    ModelLibrary& models_;
    std::vector<Instance> instances_;
    std::vector<const Mesh*> palms_, bushes_, rocks_, ruins_;
    Material foliage_;  // double-sided material for leaves
};

}  // namespace tr
