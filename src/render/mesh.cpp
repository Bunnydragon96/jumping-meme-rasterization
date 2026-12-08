#include "render/mesh.hpp"

#include <utility>

namespace tr {

void Mesh::append(const Mesh& other, const Mat4& xf) {
    uint32_t base = static_cast<uint32_t>(vertices.size());
    NormalMatrix nm = normalMatrix(xf);
    bool mirrored = determinant3(xf) < 0.0f;
    vertices.reserve(vertices.size() + other.vertices.size());
    for (const Vertex& v : other.vertices) {
        Vec3 n = normalize(nm.apply(v.normal));
        if (mirrored) n = -n;
        vertices.push_back({xf.point(v.pos), n, v.color});
    }
    indices.reserve(indices.size() + other.indices.size());
    for (size_t i = 0; i + 2 < other.indices.size(); i += 3) {
        uint32_t a = other.indices[i], b = other.indices[i + 1], c = other.indices[i + 2];
        if (mirrored) std::swap(b, c);
        indices.push_back(base + a);
        indices.push_back(base + b);
        indices.push_back(base + c);
    }
}

void Mesh::append(const Mesh& other, const Mat4& xf, const Vec3& color) {
    size_t first = vertices.size();
    append(other, xf);
    for (size_t i = first; i < vertices.size(); ++i) vertices[i].color = color;
}

void Mesh::setColor(const Vec3& c) {
    for (Vertex& v : vertices) v.color = c;
}

void Mesh::computeBounds() {
    if (vertices.empty()) {
        boundCenter = {};
        boundRadius = 0.0f;
        return;
    }
    Vec3 lo = vertices[0].pos, hi = vertices[0].pos;
    for (const Vertex& v : vertices) {
        lo = {std::min(lo.x, v.pos.x), std::min(lo.y, v.pos.y), std::min(lo.z, v.pos.z)};
        hi = {std::max(hi.x, v.pos.x), std::max(hi.y, v.pos.y), std::max(hi.z, v.pos.z)};
    }
    boundCenter = (lo + hi) * 0.5f;
    float r2 = 0.0f;
    for (const Vertex& v : vertices) {
        Vec3 d = v.pos - boundCenter;
        r2 = std::max(r2, dot(d, d));
    }
    boundRadius = std::sqrt(r2);
}

void Mesh::addFlatTriangle(Vec3 a, Vec3 b, Vec3 c, const Vec3& color, const Vec3& outwardHint) {
    Vec3 n = cross(b - a, c - a);
    if (dot(n, n) < 1e-16f) return;  // degenerate
    if (dot(n, outwardHint) < 0.0f) {
        std::swap(b, c);
        n = -n;
    }
    n = normalize(n);
    uint32_t base = static_cast<uint32_t>(vertices.size());
    vertices.push_back({a, n, color});
    vertices.push_back({b, n, color});
    vertices.push_back({c, n, color});
    indices.push_back(base);
    indices.push_back(base + 1);
    indices.push_back(base + 2);
}

void Mesh::addFlatQuad(const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d, const Vec3& color,
                       const Vec3& outwardHint) {
    addFlatTriangle(a, b, c, color, outwardHint);
    addFlatTriangle(a, c, d, color, outwardHint);
}

}  // namespace tr
