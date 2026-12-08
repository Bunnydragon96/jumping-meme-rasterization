// mesh.hpp - Indexed triangle mesh with per-vertex position, normal and color.
#pragma once

#include <cstdint>
#include <vector>

#include "core/math.hpp"

namespace tr {

struct Vertex {
    Vec3 pos;
    Vec3 normal;
    Vec3 color;
};

struct Mesh {
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;  // three per triangle, counter-clockwise front faces

    // Bounding sphere in model space, used for frustum culling.
    Vec3 boundCenter;
    float boundRadius = 0.0f;

    size_t triangleCount() const { return indices.size() / 3; }

    // Appends another mesh transformed by `xf`. Used to bake composite models
    // (a palm tree, the character head...) into a single draw call.
    void append(const Mesh& other, const Mat4& xf);
    void append(const Mesh& other, const Mat4& xf, const Vec3& color);

    void setColor(const Vec3& c);
    void computeBounds();

    // Adds one flat-shaded triangle. The winding is fixed so that its normal
    // points to the same side as `outwardHint`.
    void addFlatTriangle(Vec3 a, Vec3 b, Vec3 c, const Vec3& color, const Vec3& outwardHint);
    void addFlatQuad(const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d, const Vec3& color,
                     const Vec3& outwardHint);
};

}  // namespace tr
