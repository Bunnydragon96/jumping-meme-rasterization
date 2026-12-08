// rasterizer.hpp - Tile-based, multithreaded software rasterizer.
//
// Pipeline of one frame:
//   1. Geometry (parallel over draw commands): frustum culling, vertex
//      transform, clipping, perspective divide, back-face culling, setup.
//   2. Binning (serial, cheap): each triangle is listed in the screen tiles
//      its bounding box touches, keeping submission order.
//   3. Raster (parallel over tiles). A tile is owned by a single thread, so
//      no locks are needed on the framebuffer. Each tile runs three passes:
//        a. Visibility: fixed-point edge functions + z-buffer. Only the
//           winning triangle and its barycentric coordinates are stored.
//        b. Shading: every pixel is shaded exactly once (deferred shading),
//           with perspective-correct attributes, or filled with sky.
//        c. Decals: blended shadows on top of the shaded image.
#pragma once

#include <vector>

#include "core/profiler.hpp"
#include "core/thread_pool.hpp"
#include "render/framebuffer.hpp"
#include "render/material.hpp"

namespace tr {

class Rasterizer {
public:
    static constexpr int kAttributes = 9;  // normal (3) + color (3) + world position (3)

    Rasterizer(ThreadPool& pool, Profiler& profiler, int tileSize = 64);

    void render(const std::vector<DrawCmd>& cmds, const FrameUniforms& uniforms, Framebuffer& fb);

    int tileSize() const { return tileSize_; }

private:
    // A screen-space triangle ready to be rasterized. Interpolated values
    // are stored as "value at vertex 0 + two deltas" so a pixel only needs
    // its barycentric coordinates b1 and b2:  v = v0 + b1 * d1 + b2 * d2.
    struct SetupTri {
        int32_t X[3], Y[3];                  // 28.4 fixed-point screen coordinates
        float invArea;                       // 1 / (twice the signed area)
        float z0, dz1, dz2;                  // NDC depth
        float w0, dw1, dw2;                  // 1 / clip w
        float a0[kAttributes], da1[kAttributes], da2[kAttributes];  // attributes / w
        const Material* material;
        int16_t minX, minY, maxX, maxY;      // inclusive pixel bounding box
        bool backFacing;
    };

    struct ShadedVertex {
        Vec4 clip;
        float attr[kAttributes];
        uint8_t outcode;
    };

    struct WorkerScratch {
        std::vector<ShadedVertex> verts;
        // Visibility buffer of the tile being rasterized (tileSize^2 entries).
        std::vector<const SetupTri*> visTri;
        std::vector<float> visB1, visB2;
        uint32_t trianglesIn = 0, trianglesOut = 0, culled = 0;
    };

    void processCommand(const DrawCmd& cmd, const FrameUniforms& u, int width, int height,
                        std::vector<SetupTri>& out, WorkerScratch& scratch) const;
    void emitTriangle(const ShadedVertex& a, const ShadedVertex& b, const ShadedVertex& c, const Material& mat,
                      int width, int height, std::vector<SetupTri>& out) const;
    void rasterTile(int tileIndex, int worker, const FrameUniforms& u, Framebuffer& fb);

    ThreadPool& pool_;
    Profiler& profiler_;
    int tileSize_;
    int tilesX_ = 0, tilesY_ = 0;
    std::vector<std::vector<SetupTri>> cmdTriangles_;        // one list per draw command
    std::vector<std::vector<const SetupTri*>> tileBins_;     // one list per tile
    std::vector<WorkerScratch> scratch_;                     // one per worker thread
    Vec4 frustumPlanes_[6];
};

}  // namespace tr
