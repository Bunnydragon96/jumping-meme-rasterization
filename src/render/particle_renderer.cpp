#include "render/particle_renderer.hpp"

namespace tr {

namespace {

struct Sprite {
    float cx, cy, radius, z;
    int r, g, b;       // 0..255
    float alpha;
    ParticleShape shape;
    ParticleBlend blend;
};

constexpr int kBandHeight = 64;
constexpr float kMaxRadiusPx = 90.0f;

}  // namespace

void drawParticles(const std::vector<Particle>& particles, const FrameUniforms& u, Framebuffer& fb,
                   ThreadPool& pool) {
    if (particles.empty() || u.debugView == DebugView::Normals || u.debugView == DebugView::Depth) return;
    const int width = fb.width, height = fb.height;
    const float focal = (float(height) * 0.5f) / u.tanHalfFov;  // pixels per unit at distance 1

    std::vector<Sprite> sprites;
    sprites.reserve(particles.size());
    for (const Particle& p : particles) {
        Vec4 clip = u.viewProj * Vec4{p.pos.x, p.pos.y, p.pos.z, 1.0f};
        if (clip.w < u.zNear * 2.0f) continue;
        float iw = 1.0f / clip.w;
        Sprite s;
        s.cx = (clip.x * iw * 0.5f + 0.5f) * float(width);
        s.cy = (0.5f - clip.y * iw * 0.5f) * float(height);
        s.radius = std::min(p.size * focal * iw, kMaxRadiusPx);
        if (s.radius < 0.35f) continue;
        if (s.cx + s.radius < 0 || s.cx - s.radius >= width || s.cy + s.radius < 0 || s.cy - s.radius >= height)
            continue;
        // Depth of the point of the particle sphere nearest to the camera, so
        // a billboard is not cut in half by the surface it rests on.
        float wNear = std::max(clip.w - p.size, u.zNear);
        s.z = (-u.proj.at(2, 2) * wNear + u.proj.at(2, 3)) / wNear;
        float lifeT = p.life / p.maxLife;
        float fade = lifeT < 0.1f ? lifeT * 10.0f : 1.0f - smoothstep(0.55f, 1.0f, lifeT);
        s.alpha = saturate(p.alpha * fade);
        // Distance fog keeps far particles consistent with the scene.
        float fog = 1.0f - 1.0f / (1.0f + u.fogDensity * clip.w);
        Vec3 c = p.blend == ParticleBlend::Alpha ? lerp(p.color, u.skyHorizon, fog) : p.color * (1.0f - fog);
        s.r = int(saturate(c.x) * 255.0f);
        s.g = int(saturate(c.y) * 255.0f);
        s.b = int(saturate(c.z) * 255.0f);
        s.shape = p.shape;
        s.blend = p.blend;
        sprites.push_back(s);
    }
    if (sprites.empty()) return;

    const int bands = (height + kBandHeight - 1) / kBandHeight;
    pool.parallelFor(bands, [&](int band, int) {
        const int bandY0 = band * kBandHeight, bandY1 = std::min(bandY0 + kBandHeight, height) - 1;
        for (const Sprite& s : sprites) {
            int y0 = std::max(bandY0, int(std::floor(s.cy - s.radius)));
            int y1 = std::min(bandY1, int(std::ceil(s.cy + s.radius)));
            if (y0 > y1) continue;
            int x0 = std::max(0, int(std::floor(s.cx - s.radius)));
            int x1 = std::min(width - 1, int(std::ceil(s.cx + s.radius)));
            const float invR = 1.0f / s.radius;
            for (int y = y0; y <= y1; ++y) {
                const float dy = (float(y) + 0.5f - s.cy) * invR;
                uint32_t* row = fb.color.data() + y * width;
                const float* zrow = fb.depth.data() + y * width;
                for (int x = x0; x <= x1; ++x) {
                    if (s.z >= zrow[x]) continue;  // hidden behind geometry
                    const float dx = (float(x) + 0.5f - s.cx) * invR;
                    float a;
                    if (s.shape == ParticleShape::Diamond) {
                        // Four-pointed sparkle: bright core plus thin cross arms.
                        float ax = std::fabs(dx), ay = std::fabs(dy);
                        float m = ax + ay;
                        if (m >= 1.0f) continue;
                        float core = 1.0f - m;
                        float arms = std::max(0.0f, 1.0f - (std::min(ax, ay) * 9.0f + m));
                        a = saturate(core * core * 1.6f + arms);
                    } else {
                        float d2 = dx * dx + dy * dy;
                        if (d2 >= 1.0f) continue;
                        a = (1.0f - d2) * (1.0f - d2);
                    }
                    const uint32_t k = static_cast<uint32_t>(a * s.alpha * 256.0f);
                    if (k == 0) continue;
                    const uint32_t dst = row[x];
                    uint32_t r = (dst >> 16) & 0xFF, g = (dst >> 8) & 0xFF, b = dst & 0xFF;
                    if (s.blend == ParticleBlend::Additive) {
                        r = std::min<uint32_t>(255, r + ((uint32_t(s.r) * k) >> 8));
                        g = std::min<uint32_t>(255, g + ((uint32_t(s.g) * k) >> 8));
                        b = std::min<uint32_t>(255, b + ((uint32_t(s.b) * k) >> 8));
                    } else {
                        r = (r * (256 - k) + uint32_t(s.r) * k) >> 8;
                        g = (g * (256 - k) + uint32_t(s.g) * k) >> 8;
                        b = (b * (256 - k) + uint32_t(s.b) * k) >> 8;
                    }
                    row[x] = 0xFF000000u | (r << 16) | (g << 8) | b;
                }
            }
        }
    });
}

}  // namespace tr
