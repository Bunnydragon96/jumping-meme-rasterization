// math.hpp - Small linear algebra toolkit used by the whole project.
// Conventions: right-handed world, +Y up, the camera looks down -Z,
// matrices are column-major (m[col * 4 + row]) and multiply column vectors.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace tr {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kTwoPi = 2.0f * kPi;

inline float radians(float deg) { return deg * (kPi / 180.0f); }
inline float degrees(float rad) { return rad * (180.0f / kPi); }
inline float saturate(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }
inline float lerp(float a, float b, float t) { return a + (b - a) * t; }
inline float smoothstep(float t) {
    t = saturate(t);
    return t * t * (3.0f - 2.0f * t);
}
inline float smoothstep(float e0, float e1, float x) { return smoothstep((x - e0) / (e1 - e0)); }

// ---------------------------------------------------------------- Vec3
struct Vec3 {
    float x = 0.0f, y = 0.0f, z = 0.0f;

    constexpr Vec3() = default;
    constexpr Vec3(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}
    constexpr explicit Vec3(float v) : x(v), y(v), z(v) {}

    Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    Vec3 operator*(const Vec3& o) const { return {x * o.x, y * o.y, z * o.z}; }
    Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
    Vec3 operator/(float s) const { return {x / s, y / s, z / s}; }
    Vec3 operator-() const { return {-x, -y, -z}; }
    Vec3& operator+=(const Vec3& o) { x += o.x; y += o.y; z += o.z; return *this; }
    Vec3& operator-=(const Vec3& o) { x -= o.x; y -= o.y; z -= o.z; return *this; }
    Vec3& operator*=(float s) { x *= s; y *= s; z *= s; return *this; }
};

inline Vec3 operator*(float s, const Vec3& v) { return v * s; }
inline float dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 cross(const Vec3& a, const Vec3& b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline float length(const Vec3& v) { return std::sqrt(dot(v, v)); }
inline Vec3 normalize(const Vec3& v) {
    float len2 = dot(v, v);
    if (len2 < 1e-20f) return {0.0f, 1.0f, 0.0f};
    return v * (1.0f / std::sqrt(len2));
}
inline Vec3 lerp(const Vec3& a, const Vec3& b, float t) { return a + (b - a) * t; }

// Approximate 1 / sqrt(x) (bit trick + one Newton step, error below 0.2%).
// Several times cheaper than sqrt + divide; precise enough for shading.
inline float fastInvSqrt(float x) {
    uint32_t bits;
    std::memcpy(&bits, &x, sizeof(bits));
    bits = 0x5f375a86u - (bits >> 1);
    float y;
    std::memcpy(&y, &bits, sizeof(y));
    return y * (1.5f - 0.5f * x * y * y);
}
// Normalization for per-pixel code. The input must not be the zero vector.
inline Vec3 normalizeFast(const Vec3& v) { return v * fastInvSqrt(dot(v, v) + 1e-12f); }

// ---------------------------------------------------------------- Vec4
struct Vec4 {
    float x = 0.0f, y = 0.0f, z = 0.0f, w = 0.0f;
};

// ---------------------------------------------------------------- Mat4
struct Mat4 {
    float m[16];

    static Mat4 identity() {
        Mat4 r{};
        r.m[0] = r.m[5] = r.m[10] = r.m[15] = 1.0f;
        return r;
    }

    float& at(int row, int col) { return m[col * 4 + row]; }
    float at(int row, int col) const { return m[col * 4 + row]; }

    Mat4 operator*(const Mat4& o) const {
        Mat4 r;
        for (int c = 0; c < 4; ++c)
            for (int rIdx = 0; rIdx < 4; ++rIdx) {
                float s = 0.0f;
                for (int k = 0; k < 4; ++k) s += m[k * 4 + rIdx] * o.m[c * 4 + k];
                r.m[c * 4 + rIdx] = s;
            }
        return r;
    }

    Vec4 operator*(const Vec4& v) const {
        return {m[0] * v.x + m[4] * v.y + m[8] * v.z + m[12] * v.w,
                m[1] * v.x + m[5] * v.y + m[9] * v.z + m[13] * v.w,
                m[2] * v.x + m[6] * v.y + m[10] * v.z + m[14] * v.w,
                m[3] * v.x + m[7] * v.y + m[11] * v.z + m[15] * v.w};
    }

    // Transforms a point. A point is written as (x, y, z, 1): with w = 1 the
    // translation column (m[12], m[13], m[14]) is added to the result.
    // The matrices used here are affine (last row 0 0 0 1), so the resulting
    // w is 1 again and only x, y, z are returned.
    Vec3 point(const Vec3& p) const {
        Vec4 r = *this * Vec4{p.x, p.y, p.z, 1.0f};
        return {r.x, r.y, r.z};
    }

    // Transforms a direction. A direction is written as (x, y, z, 0): with
    // w = 0 the translation column is multiplied by 0, so it has no effect.
    Vec3 dir(const Vec3& d) const {
        Vec4 r = *this * Vec4{d.x, d.y, d.z, 0.0f};
        return {r.x, r.y, r.z};
    }

    Vec3 translation() const { return {m[12], m[13], m[14]}; }
};

inline Mat4 translate(const Vec3& t) {
    Mat4 r = Mat4::identity();
    r.m[12] = t.x; r.m[13] = t.y; r.m[14] = t.z;
    return r;
}
inline Mat4 scale(const Vec3& s) {
    Mat4 r = Mat4::identity();
    r.m[0] = s.x; r.m[5] = s.y; r.m[10] = s.z;
    return r;
}
inline Mat4 scale(float s) { return scale(Vec3(s)); }
inline Mat4 rotateX(float a) {
    Mat4 r = Mat4::identity();
    float c = std::cos(a), s = std::sin(a);
    r.at(1, 1) = c; r.at(1, 2) = -s;
    r.at(2, 1) = s; r.at(2, 2) = c;
    return r;
}
inline Mat4 rotateY(float a) {
    Mat4 r = Mat4::identity();
    float c = std::cos(a), s = std::sin(a);
    r.at(0, 0) = c; r.at(0, 2) = s;
    r.at(2, 0) = -s; r.at(2, 2) = c;
    return r;
}
inline Mat4 rotateZ(float a) {
    Mat4 r = Mat4::identity();
    float c = std::cos(a), s = std::sin(a);
    r.at(0, 0) = c; r.at(0, 1) = -s;
    r.at(1, 0) = s; r.at(1, 1) = c;
    return r;
}

// Builds an affine matrix from three basis vectors and an origin.
inline Mat4 fromBasis(const Vec3& x, const Vec3& y, const Vec3& z, const Vec3& origin) {
    Mat4 r = Mat4::identity();
    r.m[0] = x.x; r.m[1] = x.y; r.m[2] = x.z;
    r.m[4] = y.x; r.m[5] = y.y; r.m[6] = y.z;
    r.m[8] = z.x; r.m[9] = z.y; r.m[10] = z.z;
    r.m[12] = origin.x; r.m[13] = origin.y; r.m[14] = origin.z;
    return r;
}

// OpenGL-style perspective projection (clip z in [-w, w]).
inline Mat4 perspective(float fovY, float aspect, float zNear, float zFar) {
    Mat4 r{};
    float f = 1.0f / std::tan(fovY * 0.5f);
    r.at(0, 0) = f / aspect;
    r.at(1, 1) = f;
    r.at(2, 2) = (zFar + zNear) / (zNear - zFar);
    r.at(2, 3) = (2.0f * zFar * zNear) / (zNear - zFar);
    r.at(3, 2) = -1.0f;
    return r;
}

inline Mat4 lookAt(const Vec3& eye, const Vec3& target, const Vec3& up) {
    Vec3 f = normalize(target - eye);
    Vec3 s = normalize(cross(f, up));
    Vec3 u = cross(s, f);
    Mat4 r = Mat4::identity();
    r.at(0, 0) = s.x; r.at(0, 1) = s.y; r.at(0, 2) = s.z;
    r.at(1, 0) = u.x; r.at(1, 1) = u.y; r.at(1, 2) = u.z;
    r.at(2, 0) = -f.x; r.at(2, 1) = -f.y; r.at(2, 2) = -f.z;
    r.at(0, 3) = -dot(s, eye);
    r.at(1, 3) = -dot(u, eye);
    r.at(2, 3) = dot(f, eye);
    return r;
}

// Cofactor matrix of the upper 3x3 block. It equals det * inverse-transpose,
// which is exactly what normals need under non-uniform scaling.
struct NormalMatrix {
    Vec3 c0, c1, c2;
    Vec3 apply(const Vec3& n) const { return c0 * n.x + c1 * n.y + c2 * n.z; }
};
inline NormalMatrix normalMatrix(const Mat4& m) {
    Vec3 a{m.m[0], m.m[1], m.m[2]}, b{m.m[4], m.m[5], m.m[6]}, c{m.m[8], m.m[9], m.m[10]};
    return {cross(b, c), cross(c, a), cross(a, b)};
}
inline float determinant3(const Mat4& m) {
    Vec3 a{m.m[0], m.m[1], m.m[2]}, b{m.m[4], m.m[5], m.m[6]}, c{m.m[8], m.m[9], m.m[10]};
    return dot(a, cross(b, c));
}
inline float maxScale(const Mat4& m) {
    float sx = m.m[0] * m.m[0] + m.m[1] * m.m[1] + m.m[2] * m.m[2];
    float sy = m.m[4] * m.m[4] + m.m[5] * m.m[5] + m.m[6] * m.m[6];
    float sz = m.m[8] * m.m[8] + m.m[9] * m.m[9] + m.m[10] * m.m[10];
    return std::sqrt(std::max(sx, std::max(sy, sz)));
}

// Fast sine approximation (max error about 0.001). Used by per-pixel shaders.
inline float fastSin(float x) {
    // Wrap to [-pi, pi]. Rounding through an int cast avoids a call to
    // floor(), which is slow on CPUs targets without SSE4.1.
    float turns = x * (1.0f / kTwoPi);
    x -= kTwoPi * float(static_cast<int>(turns + (turns >= 0.0f ? 0.5f : -0.5f)));
    float y = 1.27323954f * x - 0.405284735f * x * std::fabs(x);
    return 0.225f * (y * std::fabs(y) - y) + y;
}
inline float fastCos(float x) { return fastSin(x + kPi * 0.5f); }

// Deterministic pseudo random generator (xorshift32). The same seed always
// produces the same scene and the same particles, which keeps benchmarks fair.
struct Rng {
    uint32_t state;
    explicit Rng(uint32_t seed = 1u) : state(seed ? seed : 1u) {}
    uint32_t nextU32() {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return state;
    }
    float next() { return (nextU32() >> 8) * (1.0f / 16777216.0f); }  // [0, 1)
    float range(float a, float b) { return a + (b - a) * next(); }
};

}  // namespace tr
