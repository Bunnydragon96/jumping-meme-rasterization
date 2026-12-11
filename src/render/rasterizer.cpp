#include "render/rasterizer.hpp"

#include <cstring>

#include "render/shading.hpp"

namespace tr {

namespace {

constexpr float kGuardBand = 6.0f;  // triangles are only clipped in X/Y beyond 6x the viewport
constexpr int kSubpixelBits = 4;
constexpr int kSubpixel = 1 << kSubpixelBits;

enum Outcode : uint8_t { kLeft = 1, kRight = 2, kBottom = 4, kTop = 8, kNear = 16, kFar = 32 };

inline uint8_t computeOutcode(const Vec4& c) {
    uint8_t code = 0;
    if (c.x < -c.w) code |= kLeft;
    if (c.x > c.w) code |= kRight;
    if (c.y < -c.w) code |= kBottom;
    if (c.y > c.w) code |= kTop;
    if (c.z < -c.w) code |= kNear;
    if (c.z > c.w) code |= kFar;
    return code;
}

// Signed distance of a clip-space vertex to each clipping plane (>= 0 is inside).
inline float clipDistance(const Vec4& c, int plane) {
    switch (plane) {
        case 0: return c.z + c.w;               // near
        case 1: return c.w - c.z;               // far
        case 2: return kGuardBand * c.w + c.x;  // guard band left
        case 3: return kGuardBand * c.w - c.x;  // guard band right
        case 4: return kGuardBand * c.w + c.y;  // guard band bottom
        default: return kGuardBand * c.w - c.y; // guard band top
    }
}

const Vec3 kWorkerColors[8] = {{0.95f, 0.30f, 0.30f}, {0.30f, 0.75f, 0.35f}, {0.30f, 0.50f, 0.95f},
                               {0.95f, 0.80f, 0.25f}, {0.80f, 0.35f, 0.90f}, {0.25f, 0.85f, 0.85f},
                               {0.95f, 0.55f, 0.20f}, {0.60f, 0.60f, 0.60f}};

}  // namespace

Rasterizer::Rasterizer(ThreadPool& pool, Profiler& profiler, int tileSize)
    : pool_(pool), profiler_(profiler), tileSize_(std::max(8, tileSize)) {}

void Rasterizer::render(const std::vector<DrawCmd>& cmds, const FrameUniforms& u, Framebuffer& fb) {
    const int width = fb.width, height = fb.height;
    tilesX_ = (width + tileSize_ - 1) / tileSize_;
    tilesY_ = (height + tileSize_ - 1) / tileSize_;
    if (tileBins_.size() != static_cast<size_t>(tilesX_ * tilesY_)) tileBins_.assign(tilesX_ * tilesY_, {});
    if (cmdTriangles_.size() < cmds.size()) cmdTriangles_.resize(cmds.size());
    if (scratch_.size() != static_cast<size_t>(pool_.size())) scratch_.assign(pool_.size(), {});

    // Frustum planes in world space (Gribb-Hartmann extraction), normalized.
    {
        const float* m = u.viewProj.m;
        auto row = [&](int i) { return Vec4{m[i], m[4 + i], m[8 + i], m[12 + i]}; };
        Vec4 r0 = row(0), r1 = row(1), r2 = row(2), r3 = row(3);
        auto combine = [](const Vec4& a, const Vec4& b, float s) {
            Vec4 p{a.x + s * b.x, a.y + s * b.y, a.z + s * b.z, a.w + s * b.w};
            float inv = 1.0f / std::sqrt(p.x * p.x + p.y * p.y + p.z * p.z);
            return Vec4{p.x * inv, p.y * inv, p.z * inv, p.w * inv};
        };
        frustumPlanes_[0] = combine(r3, r0, 1.0f);
        frustumPlanes_[1] = combine(r3, r0, -1.0f);
        frustumPlanes_[2] = combine(r3, r1, 1.0f);
        frustumPlanes_[3] = combine(r3, r1, -1.0f);
        frustumPlanes_[4] = combine(r3, r2, 1.0f);
        frustumPlanes_[5] = combine(r3, r2, -1.0f);
    }

    // ---- Stage 1: geometry -------------------------------------------------
    {
        ScopedTimer timer(profiler_, Stage::Geometry);
        for (WorkerScratch& s : scratch_) s.trianglesIn = s.trianglesOut = s.culled = 0;
        pool_.parallelFor(static_cast<int>(cmds.size()), [&](int i, int worker) {
            processCommand(cmds[i], u, width, height, cmdTriangles_[i], scratch_[worker]);
        });
        FrameCounters& c = profiler_.counters;
        c.drawCalls = static_cast<uint32_t>(cmds.size());
        c.drawCallsCulled = c.trianglesIn = c.trianglesOut = 0;
        for (const WorkerScratch& s : scratch_) {
            c.drawCallsCulled += s.culled;
            c.trianglesIn += s.trianglesIn;
            c.trianglesOut += s.trianglesOut;
        }
    }

    // ---- Stage 2: binning --------------------------------------------------
    {
        ScopedTimer timer(profiler_, Stage::Binning);
        for (auto& bin : tileBins_) bin.clear();
        for (size_t i = 0; i < cmds.size(); ++i) {
            for (const SetupTri& t : cmdTriangles_[i]) {
                int tx0 = t.minX / tileSize_, tx1 = t.maxX / tileSize_;
                int ty0 = t.minY / tileSize_, ty1 = t.maxY / tileSize_;
                for (int ty = ty0; ty <= ty1; ++ty)
                    for (int tx = tx0; tx <= tx1; ++tx) tileBins_[ty * tilesX_ + tx].push_back(&t);
            }
        }
    }

    // ---- Stage 3: rasterization and shading --------------------------------
    {
        ScopedTimer timer(profiler_, Stage::Raster);
        pool_.parallelFor(tilesX_ * tilesY_, [&](int tile, int worker) { rasterTile(tile, worker, u, fb); });
    }
}

void Rasterizer::processCommand(const DrawCmd& cmd, const FrameUniforms& u, int width, int height,
                                std::vector<SetupTri>& out, WorkerScratch& scratch) const {
    out.clear();
    const Mesh& mesh = *cmd.mesh;

    // Frustum culling with the bounding sphere of the mesh.
    if (u.frustumCulling) {
        Vec3 c = cmd.model.point(mesh.boundCenter);
        float r = mesh.boundRadius * maxScale(cmd.model);
        for (const Vec4& p : frustumPlanes_) {
            if (p.x * c.x + p.y * c.y + p.z * c.z + p.w < -r) {
                ++scratch.culled;
                return;
            }
        }
    }
    scratch.trianglesIn += static_cast<uint32_t>(mesh.triangleCount());

    // Vertex stage: world position, clip position, world normal, tinted color.
    const NormalMatrix nm = normalMatrix(cmd.model);
    const size_t vertexCount = mesh.vertices.size();
    if (scratch.verts.size() < vertexCount) scratch.verts.resize(vertexCount);
    ShadedVertex* sv = scratch.verts.data();
    for (size_t i = 0; i < vertexCount; ++i) {
        const Vertex& v = mesh.vertices[i];
        // Model matrix (4x4): the position is a point, so its homogeneous w = 1.
        Vec4 world = cmd.model * Vec4{v.pos.x, v.pos.y, v.pos.z, 1.0f};
        Vec3 wp{world.x, world.y, world.z};
        Vec3 n = nm.apply(v.normal);
        Vec3 col = v.color * cmd.material.tint;
        ShadedVertex& o = sv[i];
        // viewProj = projection * view (4x4): the result is (x, y, z, w) in clip space.
        o.clip = u.viewProj * Vec4{wp.x, wp.y, wp.z, 1.0f};
        o.outcode = computeOutcode(o.clip);
        o.attr[0] = n.x; o.attr[1] = n.y; o.attr[2] = n.z;
        o.attr[3] = col.x; o.attr[4] = col.y; o.attr[5] = col.z;
        o.attr[6] = wp.x; o.attr[7] = wp.y; o.attr[8] = wp.z;
    }

    // Primitive assembly + clipping.
    const size_t before = out.size();
    for (size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
        const ShadedVertex& a = sv[mesh.indices[i]];
        const ShadedVertex& b = sv[mesh.indices[i + 1]];
        const ShadedVertex& c = sv[mesh.indices[i + 2]];
        if (a.outcode & b.outcode & c.outcode) continue;  // fully outside one frustum plane

        uint8_t any = a.outcode | b.outcode | c.outcode;
        bool needsClip = false;
        if (any & (kNear | kFar)) {
            needsClip = true;
        } else if (any) {
            for (const ShadedVertex* v : {&a, &b, &c})
                for (int p = 2; p < 6; ++p)
                    if (clipDistance(v->clip, p) < 0.0f) needsClip = true;
        }
        if (!needsClip) {
            emitTriangle(a, b, c, cmd.material, width, height, out);
            continue;
        }

        // Sutherland-Hodgman polygon clipping in homogeneous clip space.
        ShadedVertex bufA[12], bufB[12];
        ShadedVertex* in = bufA;
        ShadedVertex* result = bufB;
        int count = 3;
        in[0] = a; in[1] = b; in[2] = c;
        for (int p = 0; p < 6 && count >= 3; ++p) {
            int outCount = 0;
            for (int k = 0; k < count; ++k) {
                const ShadedVertex& cur = in[k];
                const ShadedVertex& nxt = in[(k + 1) % count];
                float dc = clipDistance(cur.clip, p), dn = clipDistance(nxt.clip, p);
                if (dc >= 0.0f) result[outCount++] = cur;
                if ((dc >= 0.0f) != (dn >= 0.0f)) {
                    float t = dc / (dc - dn);
                    ShadedVertex& nv = result[outCount++];
                    nv.clip = {cur.clip.x + (nxt.clip.x - cur.clip.x) * t, cur.clip.y + (nxt.clip.y - cur.clip.y) * t,
                               cur.clip.z + (nxt.clip.z - cur.clip.z) * t, cur.clip.w + (nxt.clip.w - cur.clip.w) * t};
                    for (int j = 0; j < kAttributes; ++j) nv.attr[j] = cur.attr[j] + (nxt.attr[j] - cur.attr[j]) * t;
                    nv.outcode = 0;
                }
            }
            std::swap(in, result);
            count = outCount;
        }
        for (int k = 1; k + 1 < count; ++k) emitTriangle(in[0], in[k], in[k + 1], cmd.material, width, height, out);
    }
    scratch.trianglesOut += static_cast<uint32_t>(out.size() - before);
}

void Rasterizer::emitTriangle(const ShadedVertex& a, const ShadedVertex& b, const ShadedVertex& c,
                              const Material& mat, int width, int height, std::vector<SetupTri>& out) const {
    const ShadedVertex* v[3] = {&a, &b, &c};
    SetupTri t;
    float z[3], invW[3];
    for (int i = 0; i < 3; ++i) {
        float w = v[i]->clip.w;
        if (w <= 1e-6f) return;
        invW[i] = 1.0f / w;
        float sx = (v[i]->clip.x * invW[i] * 0.5f + 0.5f) * float(width);
        float sy = (0.5f - v[i]->clip.y * invW[i] * 0.5f) * float(height);
        t.X[i] = static_cast<int32_t>(std::lround(sx * kSubpixel));
        t.Y[i] = static_cast<int32_t>(std::lround(sy * kSubpixel));
        z[i] = v[i]->clip.z * invW[i];
    }

    // Signed area in screen space. Screen Y points down, so a front face
    // (counter-clockwise in NDC) has a negative area here.
    int64_t area = int64_t(t.X[1] - t.X[0]) * (t.Y[2] - t.Y[0]) - int64_t(t.X[2] - t.X[0]) * (t.Y[1] - t.Y[0]);
    if (area == 0) return;
    t.backFacing = area > 0;
    if (t.backFacing && !mat.doubleSided) return;  // back-face culling
    int i1 = 1, i2 = 2;
    if (area < 0) {
        // The rasterizer expects a positive area: swap vertices 1 and 2.
        std::swap(t.X[1], t.X[2]);
        std::swap(t.Y[1], t.Y[2]);
        std::swap(i1, i2);
        area = -area;
    }

    int minX = std::min(t.X[0], std::min(t.X[1], t.X[2])) >> kSubpixelBits;
    int maxX = (std::max(t.X[0], std::max(t.X[1], t.X[2])) + kSubpixel - 1) >> kSubpixelBits;
    int minY = std::min(t.Y[0], std::min(t.Y[1], t.Y[2])) >> kSubpixelBits;
    int maxY = (std::max(t.Y[0], std::max(t.Y[1], t.Y[2])) + kSubpixel - 1) >> kSubpixelBits;
    minX = std::max(minX, 0);
    minY = std::max(minY, 0);
    maxX = std::min(maxX, width - 1);
    maxY = std::min(maxY, height - 1);
    if (minX > maxX || minY > maxY) return;
    t.minX = static_cast<int16_t>(minX);
    t.maxX = static_cast<int16_t>(maxX);
    t.minY = static_cast<int16_t>(minY);
    t.maxY = static_cast<int16_t>(maxY);

    // Interpolation setup. Attributes are divided by w here so that linear
    // interpolation in screen space becomes perspective-correct later.
    t.invArea = 1.0f / float(area);
    t.z0 = z[0];
    t.dz1 = z[i1] - z[0];
    t.dz2 = z[i2] - z[0];
    t.w0 = invW[0];
    t.dw1 = invW[i1] - invW[0];
    t.dw2 = invW[i2] - invW[0];
    for (int j = 0; j < kAttributes; ++j) {
        float base = v[0]->attr[j] * invW[0];
        t.a0[j] = base;
        t.da1[j] = v[i1]->attr[j] * invW[i1] - base;
        t.da2[j] = v[i2]->attr[j] * invW[i2] - base;
    }
    t.material = &mat;
    out.push_back(t);
}

// Visits every pixel of `t` inside the given rectangle and calls
// fn(x, y, b1, b2) with the barycentric weights of vertices 1 and 2.
template <typename Fn>
static inline void walkTriangle(const int32_t X[3], const int32_t Y[3], float invArea, int minX, int minY, int maxX,
                                int maxY, Fn&& fn) {
    const int64_t X0 = X[0], Y0 = Y[0], X1 = X[1], Y1 = Y[1], X2 = X[2], Y2 = Y[2];

    // Edge function i is zero on the edge opposite to vertex i and grows
    // towards the inside: E(p) = dx * (py - Ya) - dy * (px - Xa).
    const int64_t dx0 = X2 - X1, dy0 = Y2 - Y1;
    const int64_t dx1 = X0 - X2, dy1 = Y0 - Y2;
    const int64_t dx2 = X1 - X0, dy2 = Y1 - Y0;
    // Top-left fill rule: pixels exactly on an edge belong to only one of
    // the two triangles that share it (no gaps, no double blending).
    const int64_t bias[3] = {(dy0 < 0 || (dy0 == 0 && dx0 > 0)) ? 0 : -1,
                             (dy1 < 0 || (dy1 == 0 && dx1 > 0)) ? 0 : -1,
                             (dy2 < 0 || (dy2 == 0 && dx2 > 0)) ? 0 : -1};

    const int64_t px = int64_t(minX) * kSubpixel + kSubpixel / 2;  // sample at pixel centers
    const int64_t py = int64_t(minY) * kSubpixel + kSubpixel / 2;
    int64_t row[3] = {dx0 * (py - Y1) - dy0 * (px - X1) + bias[0], dx1 * (py - Y2) - dy1 * (px - X2) + bias[1],
                      dx2 * (py - Y0) - dy2 * (px - X0) + bias[2]};
    const int64_t stepX[3] = {-dy0 * kSubpixel, -dy1 * kSubpixel, -dy2 * kSubpixel};
    const int64_t stepY[3] = {dx0 * kSubpixel, dx1 * kSubpixel, dx2 * kSubpixel};

    for (int y = minY; y <= maxY; ++y, row[0] += stepY[0], row[1] += stepY[1], row[2] += stepY[2]) {
        // Each edge function is linear along the row, so the covered span
        // [first, last] is found with three divisions instead of testing
        // every pixel of the bounding box.
        int64_t first = 0, last = maxX - minX;
        for (int e = 0; e < 3; ++e) {
            if (stepX[e] > 0) {
                if (row[e] < 0) first = std::max(first, (-row[e] + stepX[e] - 1) / stepX[e]);
            } else if (stepX[e] < 0) {
                last = row[e] < 0 ? -1 : std::min(last, row[e] / -stepX[e]);
            } else if (row[e] < 0) {
                last = -1;
            }
        }
        if (first > last) continue;
        int64_t e1 = row[1] + first * stepX[1] - bias[1], e2 = row[2] + first * stepX[2] - bias[2];
        const int xEnd = minX + int(last);
        for (int x = minX + int(first); x <= xEnd; ++x, e1 += stepX[1], e2 += stepX[2])
            fn(x, y, float(e1) * invArea, float(e2) * invArea);
    }
}

void Rasterizer::rasterTile(int tileIndex, int worker, const FrameUniforms& u, Framebuffer& fb) {
    const int width = fb.width, height = fb.height;
    const int tileX0 = (tileIndex % tilesX_) * tileSize_, tileY0 = (tileIndex / tilesX_) * tileSize_;
    const int tileX1 = std::min(tileX0 + tileSize_, width) - 1, tileY1 = std::min(tileY0 + tileSize_, height) - 1;
    uint32_t* const color = fb.color.data();
    float* const depth = fb.depth.data();

    WorkerScratch& scratch = scratch_[worker];
    const size_t tilePixels = static_cast<size_t>(tileSize_) * tileSize_;
    if (scratch.visTri.size() != tilePixels) {
        scratch.visTri.resize(tilePixels);
        scratch.visB1.resize(tilePixels);
        scratch.visB2.resize(tilePixels);
    }
    const SetupTri** visTri = scratch.visTri.data();
    float* visB1 = scratch.visB1.data();
    float* visB2 = scratch.visB2.data();
    std::fill(visTri, visTri + tilePixels, nullptr);
    for (int y = tileY0; y <= tileY1; ++y)
        std::fill(depth + y * width + tileX0, depth + y * width + tileX1 + 1, 1.0f);

    // ---- Pass a: visibility. Find the nearest opaque triangle per pixel. ----
    bool hasDecals = false;
    for (const SetupTri* tp : tileBins_[tileIndex]) {
        const SetupTri& t = *tp;
        if (t.material->kind == ShadeKind::Shadow) {
            hasDecals = true;
            continue;
        }
        const int minX = std::max<int>(t.minX, tileX0), maxX = std::min<int>(t.maxX, tileX1);
        const int minY = std::max<int>(t.minY, tileY0), maxY = std::min<int>(t.maxY, tileY1);
        if (minX > maxX || minY > maxY) continue;
        walkTriangle(t.X, t.Y, t.invArea, minX, minY, maxX, maxY, [&](int x, int y, float b1, float b2) {
            const float z = t.z0 + b1 * t.dz1 + b2 * t.dz2;
            const int idx = y * width + x;
            if (z >= depth[idx]) return;  // depth test
            depth[idx] = z;
            const int local = (y - tileY0) * tileSize_ + (x - tileX0);
            visTri[local] = tp;
            visB1[local] = b1;
            visB2[local] = b2;
        });
    }

    // ---- Pass b: shading. Each pixel is shaded once, or filled with sky. ----
    const Vec3 workerColor = kWorkerColors[worker % 8];
    for (int y = tileY0; y <= tileY1; ++y) {
        const float ndcY = 1.0f - (float(y) + 0.5f) / float(height) * 2.0f;
        for (int x = tileX0; x <= tileX1; ++x) {
            const int idx = y * width + x;
            const int local = (y - tileY0) * tileSize_ + (x - tileX0);
            const SetupTri* tp = visTri[local];
            Vec3 c;
            if (tp) {
                const SetupTri& t = *tp;
                const float b1 = visB1[local], b2 = visB2[local];
                // Perspective-correct interpolation: attributes were divided
                // by w at setup, so dividing by the interpolated 1/w fixes them.
                const float w = 1.0f / (t.w0 + b1 * t.dw1 + b2 * t.dw2);
                float a[kAttributes];
                for (int j = 0; j < kAttributes; ++j) a[j] = (t.a0[j] + b1 * t.da1[j] + b2 * t.da2[j]) * w;
                const Vec3 normal = Vec3{a[0], a[1], a[2]} * (t.backFacing ? -1.0f : 1.0f);
                const Vec3 albedo{a[3], a[4], a[5]};
                const Vec3 worldPos{a[6], a[7], a[8]};
                switch (u.debugView) {
                    case DebugView::Normals:
                        c = normalize(normal) * 0.5f + Vec3(0.5f);
                        break;
                    case DebugView::Depth:
                        c = Vec3(1.0f / (1.0f + w * 0.03f));
                        break;
                    default:
                        c = t.material->kind == ShadeKind::Water ? shadeWater(albedo, worldPos, w, u)
                                                                 : shadeLit(*t.material, normal, albedo, worldPos, w, u);
                        break;
                }
            } else if (u.debugView == DebugView::Normals || u.debugView == DebugView::Depth) {
                c = Vec3(0.0f);
            } else {
                const float ndcX = (float(x) + 0.5f) / float(width) * 2.0f - 1.0f;
                Vec3 dir = normalizeFast(u.camForward + u.camRight * (ndcX * u.tanHalfFov * u.aspect) +
                                         u.camUp * (ndcY * u.tanHalfFov));
                c = skyColor(dir, u);
            }
            if (u.debugView == DebugView::Tiles) {
                // Tint by the worker thread that rendered this tile and draw the tile grid.
                c = lerp(Vec3{saturate(c.x), saturate(c.y), saturate(c.z)}, workerColor, 0.38f);
                if (x == tileX0 || y == tileY0) c = c * 0.55f;
            }
            color[idx] = packColor(c);
        }
    }

    // ---- Pass c: decals. Blob shadows darken the shaded image. ----
    if (!hasDecals || u.debugView != DebugView::Shaded) return;
    for (const SetupTri* tp : tileBins_[tileIndex]) {
        const SetupTri& t = *tp;
        if (t.material->kind != ShadeKind::Shadow) continue;
        const int minX = std::max<int>(t.minX, tileX0), maxX = std::min<int>(t.maxX, tileX1);
        const int minY = std::max<int>(t.minY, tileY0), maxY = std::min<int>(t.maxY, tileY1);
        if (minX > maxX || minY > maxY) continue;
        walkTriangle(t.X, t.Y, t.invArea, minX, minY, maxX, maxY, [&](int x, int y, float b1, float b2) {
            const int idx = y * width + x;
            const float z = t.z0 + b1 * t.dz1 + b2 * t.dz2;
            if (z - 0.0005f >= depth[idx]) return;  // hidden behind something
            const float w = 1.0f / (t.w0 + b1 * t.dw1 + b2 * t.dw2);
            // The red channel of the decal color holds the shadow strength.
            const float strength = saturate((t.a0[3] + b1 * t.da1[3] + b2 * t.da2[3]) * w) * 0.5f;
            const uint32_t dst = color[idx];
            const uint32_t k = static_cast<uint32_t>((1.0f - strength) * 256.0f);
            const uint32_t r = (((dst >> 16) & 0xFF) * k) >> 8, g = (((dst >> 8) & 0xFF) * k) >> 8,
                           b = ((dst & 0xFF) * k) >> 8;
            color[idx] = 0xFF000000u | (r << 16) | (g << 8) | b;
        });
    }
}

}  // namespace tr
