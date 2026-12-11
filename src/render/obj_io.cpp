#include "render/obj_io.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <unordered_map>

namespace tr {

namespace {

// Resolves a 1-based (or negative, relative) OBJ index to a 0-based one.
bool resolveIndex(long idx, size_t count, size_t* out) {
    if (idx > 0 && size_t(idx) <= count) {
        *out = size_t(idx - 1);
        return true;
    }
    if (idx < 0 && size_t(-idx) <= count) {
        *out = count - size_t(-idx);
        return true;
    }
    return false;
}

bool fail(std::string* error, const std::string& path, int line, const char* what) {
    if (error) *error = path + ":" + std::to_string(line) + ": " + what;
    return false;
}

}  // namespace

bool loadObj(const std::string& path, Mesh& out, std::string* error) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        if (error) *error = "no se pudo abrir " + path;
        return false;
    }
    std::stringstream buffer;
    buffer << file.rdbuf();
    const std::string text = buffer.str();

    std::vector<Vec3> positions, colors, normals;
    // One output vertex per distinct (position, normal) pair.
    std::unordered_map<uint64_t, uint32_t> corners;
    out = Mesh{};

    const char* p = text.c_str();
    int lineNo = 0;
    while (*p) {
        const char* lineEnd = std::strchr(p, '\n');
        if (!lineEnd) lineEnd = p + std::strlen(p);
        ++lineNo;
        std::string line(p, lineEnd);
        p = *lineEnd ? lineEnd + 1 : lineEnd;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const char* s = line.c_str();
        while (*s == ' ' || *s == '\t') ++s;

        if (s[0] == 'v' && s[1] == ' ') {
            float f[6] = {0, 0, 0, 1, 1, 1};
            char* cur = const_cast<char*>(s + 2);
            int n = 0;
            for (; n < 6; ++n) {
                char* next = nullptr;
                float v = std::strtof(cur, &next);
                if (next == cur) break;
                f[n] = v;
                cur = next;
            }
            if (n < 3) return fail(error, path, lineNo, "vertice incompleto");
            positions.push_back({f[0], f[1], f[2]});
            colors.push_back(n >= 6 ? Vec3{f[3], f[4], f[5]} : Vec3(1.0f));
        } else if (s[0] == 'v' && s[1] == 'n' && s[2] == ' ') {
            char* cur = const_cast<char*>(s + 3);
            float f[3];
            for (float& v : f) {
                char* next = nullptr;
                v = std::strtof(cur, &next);
                if (next == cur) return fail(error, path, lineNo, "normal incompleta");
                cur = next;
            }
            normals.push_back({f[0], f[1], f[2]});
        } else if (s[0] == 'f' && s[1] == ' ') {
            // Parse every corner as (position, normal) indices.
            struct Corner {
                size_t v;
                long n;  // -1 = no normal
            };
            std::vector<Corner> poly;
            const char* c = s + 2;
            while (*c) {
                while (*c == ' ' || *c == '\t') ++c;
                if (!*c) break;
                char* next = nullptr;
                long vi = std::strtol(c, &next, 10);
                if (next == c) return fail(error, path, lineNo, "cara invalida");
                c = next;
                long ni = 0;
                if (*c == '/') {
                    ++c;
                    if (*c != '/') {  // texture index: read and ignored
                        std::strtol(c, &next, 10);
                        c = next;
                    }
                    if (*c == '/') {
                        ++c;
                        ni = std::strtol(c, &next, 10);
                        c = next;
                    }
                }
                Corner corner{};
                if (!resolveIndex(vi, positions.size(), &corner.v))
                    return fail(error, path, lineNo, "indice de vertice fuera de rango");
                size_t nIdx = 0;
                corner.n = (ni != 0 && resolveIndex(ni, normals.size(), &nIdx)) ? long(nIdx) : -1;
                poly.push_back(corner);
                while (*c && *c != ' ' && *c != '\t') ++c;
            }
            if (poly.size() < 3) return fail(error, path, lineNo, "cara con menos de 3 vertices");

            for (size_t k = 1; k + 1 < poly.size(); ++k) {
                const Corner tri[3] = {poly[0], poly[k], poly[k + 1]};
                Vec3 faceN = cross(positions[tri[1].v] - positions[tri[0].v], positions[tri[2].v] - positions[tri[0].v]);
                if (dot(faceN, faceN) < 1e-20f) continue;  // degenerate
                faceN = normalize(faceN);
                for (const Corner& cr : tri) {
                    if (cr.n < 0) {
                        // No normal in the file: flat vertex, never shared.
                        out.indices.push_back(uint32_t(out.vertices.size()));
                        out.vertices.push_back({positions[cr.v], faceN, colors[cr.v]});
                        continue;
                    }
                    uint64_t key = (uint64_t(cr.v) << 32) | uint64_t(cr.n);
                    auto it = corners.find(key);
                    if (it == corners.end()) {
                        it = corners.emplace(key, uint32_t(out.vertices.size())).first;
                        out.vertices.push_back({positions[cr.v], normalize(normals[size_t(cr.n)]), colors[cr.v]});
                    }
                    out.indices.push_back(it->second);
                }
            }
        }
        // Everything else (comments, o, g, s, usemtl, mtllib, vt) is ignored.
    }

    if (out.indices.empty()) {
        if (error) *error = path + ": el modelo no tiene triangulos";
        return false;
    }
    out.computeBounds();
    return true;
}

bool saveObj(const Mesh& mesh, const std::string& path, const std::string& header) {
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return false;
    std::fprintf(f, "%s", header.c_str());
    std::fprintf(f, "# %zu vertices, %zu triangulos\n", mesh.vertices.size(), mesh.triangleCount());
    std::fprintf(f, "# Formato: v x y z r g b (color por vertice), vn nx ny nz, f v//vn\n");

    // Positions and normals are deduplicated so the file stays small; flat
    // shaded faces simply reuse a position with different normals.
    auto keyOf = [](const Vec3& a) {
        char buf[96];
        std::snprintf(buf, sizeof(buf), "%.6g %.6g %.6g", double(a.x), double(a.y), double(a.z));
        return std::string(buf);
    };
    std::unordered_map<std::string, uint32_t> posIndex, nrmIndex;
    std::vector<uint32_t> vRef(mesh.vertices.size()), nRef(mesh.vertices.size());
    std::string vBlock, nBlock;
    for (size_t i = 0; i < mesh.vertices.size(); ++i) {
        const Vertex& v = mesh.vertices[i];
        char col[64];
        std::snprintf(col, sizeof(col), " %.4g %.4g %.4g", double(v.color.x), double(v.color.y), double(v.color.z));
        std::string pk = keyOf(v.pos) + col;
        auto pi = posIndex.find(pk);
        if (pi == posIndex.end()) {
            pi = posIndex.emplace(pk, uint32_t(posIndex.size() + 1)).first;
            vBlock += "v " + pk + "\n";
        }
        vRef[i] = pi->second;
        std::string nk = keyOf(v.normal);
        auto ni = nrmIndex.find(nk);
        if (ni == nrmIndex.end()) {
            ni = nrmIndex.emplace(nk, uint32_t(nrmIndex.size() + 1)).first;
            nBlock += "vn " + nk + "\n";
        }
        nRef[i] = ni->second;
    }
    std::fputs(vBlock.c_str(), f);
    std::fputs(nBlock.c_str(), f);
    for (size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
        uint32_t a = mesh.indices[i], b = mesh.indices[i + 1], c = mesh.indices[i + 2];
        std::fprintf(f, "f %u//%u %u//%u %u//%u\n", vRef[a], nRef[a], vRef[b], nRef[b], vRef[c], nRef[c]);
    }
    bool ok = std::ferror(f) == 0;
    std::fclose(f);
    return ok;
}

}  // namespace tr
