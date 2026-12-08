#include "render/primitives.hpp"

#include <utility>

namespace tr::prim {

namespace {

// Makes every triangle wind counter-clockwise as seen from the side its
// vertex normals point to. This removes any guesswork from index generation.
void fixWinding(Mesh& m) {
    for (size_t i = 0; i + 2 < m.indices.size(); i += 3) {
        const Vertex& a = m.vertices[m.indices[i]];
        const Vertex& b = m.vertices[m.indices[i + 1]];
        const Vertex& c = m.vertices[m.indices[i + 2]];
        Vec3 n = cross(b.pos - a.pos, c.pos - a.pos);
        if (dot(n, a.normal + b.normal + c.normal) < 0.0f) std::swap(m.indices[i + 1], m.indices[i + 2]);
    }
}

void addTriangleIfValid(Mesh& m, uint32_t a, uint32_t b, uint32_t c) {
    Vec3 n = cross(m.vertices[b].pos - m.vertices[a].pos, m.vertices[c].pos - m.vertices[a].pos);
    if (dot(n, n) < 1e-14f) return;  // skips the degenerate triangles at sphere poles
    m.indices.push_back(a);
    m.indices.push_back(b);
    m.indices.push_back(c);
}

}  // namespace

Mesh box(const Vec3& h, const Vec3& color) {
    Mesh m;
    const Vec3 axes[6] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
    for (const Vec3& n : axes) {
        // Two vectors perpendicular to the face normal.
        Vec3 u = std::fabs(n.y) > 0.5f ? Vec3{1, 0, 0} : Vec3{0, 1, 0};
        Vec3 v = cross(n, u);
        Vec3 c = n * h, du = u * h, dv = v * h;
        m.addFlatQuad(c - du - dv, c + du - dv, c + du + dv, c - du + dv, color, n);
    }
    m.computeBounds();
    return m;
}

Mesh ellipsoid(const Vec3& radii, int slices, int stacks, const Vec3& color) {
    Mesh m;
    for (int i = 0; i <= stacks; ++i) {
        float phi = kPi * float(i) / float(stacks);
        for (int j = 0; j <= slices; ++j) {
            float theta = kTwoPi * float(j) / float(slices);
            Vec3 unit{std::sin(phi) * std::cos(theta), std::cos(phi), std::sin(phi) * std::sin(theta)};
            // Normal of an ellipsoid: gradient of its implicit equation.
            Vec3 n = normalize(Vec3{unit.x / radii.x, unit.y / radii.y, unit.z / radii.z});
            m.vertices.push_back({unit * radii, n, color});
        }
    }
    for (int i = 0; i < stacks; ++i)
        for (int j = 0; j < slices; ++j) {
            uint32_t a = i * (slices + 1) + j, b = a + slices + 1, c = b + 1, d = a + 1;
            addTriangleIfValid(m, a, b, c);
            addTriangleIfValid(m, a, c, d);
        }
    fixWinding(m);
    m.computeBounds();
    return m;
}

Mesh sphere(float radius, int slices, int stacks, const Vec3& color) {
    return ellipsoid(Vec3(radius), slices, stacks, color);
}

Mesh cylinder(float rBottom, float rTop, float height, int segments, const Vec3& color, bool caps) {
    Mesh m;
    float slope = (rBottom - rTop) / height;
    for (int j = 0; j <= segments; ++j) {
        float a = kTwoPi * float(j) / float(segments);
        float c = std::cos(a), s = std::sin(a);
        Vec3 n = normalize(Vec3{c, slope, s});
        m.vertices.push_back({{rBottom * c, 0.0f, rBottom * s}, n, color});
        m.vertices.push_back({{rTop * c, height, rTop * s}, n, color});
    }
    for (int j = 0; j < segments; ++j) {
        uint32_t a = j * 2, b = a + 1, c = a + 3, d = a + 2;
        addTriangleIfValid(m, a, b, c);
        addTriangleIfValid(m, a, c, d);
    }
    if (caps) {
        for (int cap = 0; cap < 2; ++cap) {
            float r = cap == 0 ? rBottom : rTop;
            if (r <= 1e-5f) continue;
            float y = cap == 0 ? 0.0f : height;
            Vec3 n{0.0f, cap == 0 ? -1.0f : 1.0f, 0.0f};
            uint32_t center = static_cast<uint32_t>(m.vertices.size());
            m.vertices.push_back({{0.0f, y, 0.0f}, n, color});
            for (int j = 0; j <= segments; ++j) {
                float a = kTwoPi * float(j) / float(segments);
                m.vertices.push_back({{r * std::cos(a), y, r * std::sin(a)}, n, color});
            }
            for (int j = 0; j < segments; ++j) addTriangleIfValid(m, center, center + 1 + j, center + 2 + j);
        }
    }
    fixWinding(m);
    m.computeBounds();
    return m;
}

Mesh torus(float R, float r, int segments, int sides, const Vec3& color) {
    Mesh m;
    for (int i = 0; i <= segments; ++i) {
        float u = kTwoPi * float(i) / float(segments);
        Vec3 radial{std::cos(u), 0.0f, std::sin(u)};
        for (int j = 0; j <= sides; ++j) {
            float v = kTwoPi * float(j) / float(sides);
            Vec3 n = radial * std::cos(v) + Vec3{0, 1, 0} * std::sin(v);
            m.vertices.push_back({radial * R + n * r, n, color});
        }
    }
    for (int i = 0; i < segments; ++i)
        for (int j = 0; j < sides; ++j) {
            uint32_t a = i * (sides + 1) + j, b = a + sides + 1, c = b + 1, d = a + 1;
            addTriangleIfValid(m, a, b, c);
            addTriangleIfValid(m, a, c, d);
        }
    fixWinding(m);
    m.computeBounds();
    return m;
}

Mesh grid(float sizeX, float sizeZ, int cellsX, int cellsZ, const Vec3& color) {
    Mesh m;
    for (int z = 0; z <= cellsZ; ++z)
        for (int x = 0; x <= cellsX; ++x) {
            Vec3 p{(float(x) / cellsX - 0.5f) * sizeX, 0.0f, (float(z) / cellsZ - 0.5f) * sizeZ};
            m.vertices.push_back({p, {0, 1, 0}, color});
        }
    for (int z = 0; z < cellsZ; ++z)
        for (int x = 0; x < cellsX; ++x) {
            uint32_t a = z * (cellsX + 1) + x, b = a + 1, c = a + cellsX + 2, d = a + cellsX + 1;
            addTriangleIfValid(m, a, b, c);
            addTriangleIfValid(m, a, c, d);
        }
    fixWinding(m);
    m.computeBounds();
    return m;
}

Mesh disc(float radius, int segments, const Vec3& centerColor, const Vec3& rimColor) {
    Mesh m;
    m.vertices.push_back({{0, 0, 0}, {0, 1, 0}, centerColor});
    for (int j = 0; j <= segments; ++j) {
        float a = kTwoPi * float(j) / float(segments);
        m.vertices.push_back({{radius * std::cos(a), 0.0f, radius * std::sin(a)}, {0, 1, 0}, rimColor});
    }
    for (int j = 0; j < segments; ++j) addTriangleIfValid(m, 0, 1 + j, 2 + j);
    fixWinding(m);
    m.computeBounds();
    return m;
}

Mesh flatShaded(const Mesh& src) {
    Mesh m;
    m.vertices.reserve(src.indices.size());
    m.indices.reserve(src.indices.size());
    for (size_t i = 0; i + 2 < src.indices.size(); i += 3) {
        Vertex a = src.vertices[src.indices[i]];
        Vertex b = src.vertices[src.indices[i + 1]];
        Vertex c = src.vertices[src.indices[i + 2]];
        Vec3 n = cross(b.pos - a.pos, c.pos - a.pos);
        if (dot(n, n) < 1e-16f) continue;
        n = normalize(n);
        a.normal = b.normal = c.normal = n;
        uint32_t base = static_cast<uint32_t>(m.vertices.size());
        m.vertices.push_back(a);
        m.vertices.push_back(b);
        m.vertices.push_back(c);
        m.indices.push_back(base);
        m.indices.push_back(base + 1);
        m.indices.push_back(base + 2);
    }
    m.computeBounds();
    return m;
}

Mesh rock(const Vec3& radii, uint32_t seed, const Vec3& color) {
    Mesh s = sphere(1.0f, 7, 5, color);
    float s1 = float(seed % 97) * 0.37f, s2 = float(seed % 53) * 0.71f;
    for (Vertex& v : s.vertices) {
        // Displacement is a function of position, so the duplicated vertices
        // along the sphere seam move together and no cracks appear.
        const Vec3& p = v.pos;
        float d = 1.0f + 0.22f * std::sin(p.x * 3.1f + p.y * 2.3f + s1) +
                  0.16f * std::sin(p.z * 4.3f - p.y * 3.7f + s2) + 0.10f * std::sin(p.x * 7.0f + p.z * 5.0f + s1 * 2.0f);
        v.pos = p * d * radii;
    }
    return flatShaded(s);
}

Mesh loft(const std::vector<LoftRing>& rings, int sides, uint32_t seed, float jitter,
          const std::function<Vec3(int)>& sideColor, const Vec3& topColor) {
    Mesh m;
    Rng rng(seed);
    int ringCount = static_cast<int>(rings.size());
    std::vector<Vec3> pts(static_cast<size_t>(ringCount) * sides);
    for (int k = 0; k < ringCount; ++k)
        for (int s = 0; s < sides; ++s) {
            float a = kTwoPi * (float(s) + rng.range(-0.25f, 0.25f) * (jitter > 0.0f ? 1.0f : 0.0f)) / float(sides);
            float f = 1.0f + rng.range(-jitter, jitter);
            pts[k * sides + s] = {rings[k].rx * f * std::cos(a), rings[k].y, rings[k].rz * f * std::sin(a)};
        }
    // Side bands.
    for (int k = 0; k + 1 < ringCount; ++k) {
        Vec3 color = sideColor(k);
        for (int s = 0; s < sides; ++s) {
            int s1 = (s + 1) % sides;
            const Vec3& a = pts[k * sides + s];
            const Vec3& b = pts[k * sides + s1];
            const Vec3& c = pts[(k + 1) * sides + s1];
            const Vec3& d = pts[(k + 1) * sides + s];
            Vec3 centroid = (a + b + c + d) * 0.25f;
            Vec3 hint{centroid.x, 0.0f, centroid.z};
            // Slight per-face tint variation gives the rock a hand-built look.
            Vec3 tinted = color * rng.range(0.9f, 1.08f);
            m.addFlatQuad(a, b, c, d, tinted, hint);
        }
    }
    // Caps (triangle fans).
    for (int cap = 0; cap < 2; ++cap) {
        int k = cap == 0 ? 0 : ringCount - 1;
        Vec3 center{0.0f, rings[k].y, 0.0f};
        Vec3 hint{0.0f, cap == 0 ? 1.0f : -1.0f, 0.0f};
        Vec3 color = cap == 0 ? topColor : sideColor(ringCount - 2);
        for (int s = 0; s < sides; ++s)
            m.addFlatTriangle(center, pts[k * sides + s], pts[k * sides + (s + 1) % sides], color, hint);
    }
    m.computeBounds();
    return m;
}

}  // namespace tr::prim
