// material.hpp - Data the scene hands to the rasterizer every frame.
#pragma once

#include <cstdint>

#include "core/math.hpp"
#include "render/mesh.hpp"

namespace tr {

enum class ShadeKind : uint8_t {
    Lit,     // opaque surface: hemispheric ambient + sun diffuse + optional specular
    Water,   // animated procedural waves with sky reflection
    Shadow   // darkens what is already in the framebuffer (blob shadow decal)
};

struct Material {
    Vec3 tint{1.0f, 1.0f, 1.0f};  // multiplies the vertex color
    float emissive = 0.0f;        // 0 = fully lit, 1 = ignores lighting
    float specular = 0.0f;        // highlight strength
    float shininess = 32.0f;      // highlight exponent
    ShadeKind kind = ShadeKind::Lit;
    bool doubleSided = false;     // disables back-face culling (leaves, sails)
};

// One mesh instance to draw this frame.
struct DrawCmd {
    const Mesh* mesh = nullptr;
    Mat4 model = Mat4::identity();
    Material material;
};

enum class DebugView : int { Shaded = 0, Normals, Depth, Tiles, Count };

// Per-frame constants shared by every stage of the pipeline.
struct FrameUniforms {
    Mat4 view, proj, viewProj;
    Vec3 camPos, camRight, camUp, camForward;
    float tanHalfFov = 1.0f, aspect = 1.0f;
    float zNear = 0.1f, zFar = 1000.0f;

    Vec3 sunDir{0.0f, 1.0f, 0.0f};  // unit vector pointing towards the sun
    Vec3 sunColor{1.0f, 1.0f, 1.0f};
    Vec3 skyAmbient, groundAmbient;
    Vec3 skyZenith, skyHorizon;     // skyHorizon doubles as the fog color
    float fogDensity = 0.0f;
    float time = 0.0f;

    DebugView debugView = DebugView::Shaded;
    bool frustumCulling = true;
};

}  // namespace tr
