// primitives.hpp - Procedural meshes. Every model in the project is built from
// these functions, so the project ships without any external 3D asset.
#pragma once

#include <functional>
#include <vector>

#include "render/mesh.hpp"

namespace tr::prim {

// Axis-aligned box centered at the origin. `half` holds the half extents.
Mesh box(const Vec3& half, const Vec3& color);

// UV sphere centered at the origin (smooth shading).
Mesh sphere(float radius, int slices, int stacks, const Vec3& color);

// Sphere scaled per axis (an ellipsoid) with correct normals.
Mesh ellipsoid(const Vec3& radii, int slices, int stacks, const Vec3& color);

// Truncated cone along +Y from y = 0 to y = height. rTop = 0 gives a cone.
Mesh cylinder(float rBottom, float rTop, float height, int segments, const Vec3& color, bool caps = true);

// Torus lying on the XZ plane (its axis is +Y).
Mesh torus(float majorRadius, float minorRadius, int segments, int sides, const Vec3& color);

// Flat grid on the XZ plane centered at the origin, normal +Y.
Mesh grid(float sizeX, float sizeZ, int cellsX, int cellsZ, const Vec3& color);

// Disc on the XZ plane whose color fades from center to rim (blob shadows).
Mesh disc(float radius, int segments, const Vec3& centerColor, const Vec3& rimColor);

// Low-poly boulder: a displaced, flat-shaded sphere.
Mesh rock(const Vec3& radii, uint32_t seed, const Vec3& color);

// One ring of a lofted shape: an ellipse at height y.
struct LoftRing {
    float y, rx, rz;
};

// Stacks elliptical rings (listed from top to bottom) into a flat-shaded rocky
// column. `sideColor(k)` gives the color of the band between rings k and k+1.
Mesh loft(const std::vector<LoftRing>& rings, int sides, uint32_t seed, float jitter,
          const std::function<Vec3(int)>& sideColor, const Vec3& topColor);

// Returns a copy with every triangle given its own face normal.
Mesh flatShaded(const Mesh& m);

}  // namespace tr::prim
