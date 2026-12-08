// shading.hpp - Per-pixel "fragment shaders" of the software pipeline.
// They are inline so the compiler can fold them into the rasterizer loop.
#pragma once

#include "render/material.hpp"

namespace tr {

// Cheap approximation of 1 - exp(-x) for x >= 0, used for distance fog.
inline float fogAmount(float density, float dist) {
    float x = density * dist;
    return 1.0f - 1.0f / (1.0f + x + 0.5f * x * x);
}

// Sky color for a normalized view direction: vertical gradient plus sun glow.
inline Vec3 skyColor(const Vec3& dir, const FrameUniforms& u) {
    float t = dir.y > 0.0f ? dir.y * fastInvSqrt(dir.y + 1e-6f) : 0.0f;  // ~sqrt(dir.y)
    Vec3 c = lerp(u.skyHorizon, u.skyZenith, t);
    float d = dot(dir, u.sunDir);
    if (d > 0.6f) {  // only pixels near the sun pay for the glow
        float d2 = d * d, d4 = d2 * d2, d8 = d4 * d4, d16 = d8 * d8;
        c += u.sunColor * (d16 * 0.12f);
        if (d > 0.99f) {
            float d64 = d16 * d16 * d16 * d16, d256 = d64 * d64 * d64 * d64;
            c += u.sunColor * (d256 * d256 * d256 * 1.2f);  // d^768: a small bright disc
        }
    }
    return c;
}

inline Vec3 shadeLit(const Material& m, const Vec3& normal, const Vec3& albedo, const Vec3& worldPos, float dist,
                     const FrameUniforms& u) {
    Vec3 n = normalizeFast(normal);
    float ndl = std::max(dot(n, u.sunDir), 0.0f);
    Vec3 light = lerp(u.groundAmbient, u.skyAmbient, n.y * 0.5f + 0.5f) + u.sunColor * ndl;
    Vec3 c = albedo * light;
    if (m.specular > 0.0f) {
        Vec3 v = normalize(u.camPos - worldPos);
        Vec3 h = normalize(v + u.sunDir);
        c += u.sunColor * (std::pow(std::max(dot(n, h), 0.0f), m.shininess) * m.specular);
    }
    if (m.emissive > 0.0f) c = lerp(c, albedo, m.emissive);
    return lerp(c, u.skyHorizon, fogAmount(u.fogDensity, dist));
}

// Procedural sea: the surface is a flat grid, the waves exist only in the
// normal that is computed here from sums of sines (analytic derivatives).
inline Vec3 shadeWater(const Vec3& albedo, const Vec3& worldPos, float dist, const FrameUniforms& u) {
    float t = u.time, px = worldPos.x, pz = worldPos.z;
    float atten = 1.0f / (1.0f + dist * 0.02f);  // calmer far away, avoids shimmering
    // Four waves travelling in unrelated directions. Each one adds its slope
    // along its own direction, which avoids a regular checkerboard pattern.
    float w0 = fastCos((px * 0.80f + pz * 0.60f) * 0.33f + t * 1.3f) * 0.110f;
    float w1 = fastCos((px * -0.50f + pz * 0.87f) * 0.52f - t * 1.1f) * 0.085f;
    float w2 = fastCos((px * 0.26f - pz * 0.97f) * 1.17f + t * 2.1f) * 0.050f * atten;
    // The finest ripple is invisible far away, so distant pixels skip it.
    float w3 = dist < 90.0f ? fastCos((px * 0.97f + pz * 0.26f) * 2.31f - t * 2.9f) * 0.030f * atten * atten : 0.0f;
    float sx = (w0 * 0.80f - w1 * 0.50f + w2 * 0.26f + w3 * 0.97f) * atten;
    float sz = (w0 * 0.60f + w1 * 0.87f - w2 * 0.97f + w3 * 0.26f) * atten;
    Vec3 n = normalizeFast(Vec3{-sx, 1.0f, -sz});

    Vec3 v = normalizeFast(u.camPos - worldPos);
    float ndv = std::max(dot(n, v), 0.0f);
    float fresnel = (1.0f - ndv) * (1.0f - ndv) * (1.0f - ndv);
    float ndl = std::max(dot(n, u.sunDir), 0.0f);

    Vec3 body = albedo * (0.55f + 0.45f * ndl) + Vec3{0.02f, 0.10f, 0.09f} * (sx + sz) * 4.0f;
    Vec3 r = n * (2.0f * dot(n, v)) - v;  // reflected view direction
    Vec3 reflection = lerp(u.skyHorizon, u.skyZenith, saturate(r.y));
    Vec3 c = lerp(body, reflection, 0.12f + 0.75f * fresnel);

    Vec3 h = v + u.sunDir;
    float nh = dot(n, h);
    // Sun sparkle (n.h)^128. It is negligible unless n.h is close to 1, so
    // most pixels skip it. Comparing squares avoids normalizing h first.
    if (nh > 0.0f && nh * nh > 0.9f * dot(h, h)) {
        float s2 = nh * nh / dot(h, h), s4 = s2 * s2, s16 = s4 * s4 * s4 * s4, s64 = s16 * s16 * s16 * s16;
        c += u.sunColor * (s64 * 0.9f);  // s2^64 = (n.h)^128
    }
    return lerp(c, u.skyHorizon, fogAmount(u.fogDensity, dist));
}

}  // namespace tr
