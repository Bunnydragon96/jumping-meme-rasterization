// obj_io.hpp - Reads and writes Wavefront OBJ model files.
//
// Every model of the project (scenery and characters) lives in assets/models
// as a plain-text .obj file. The program only loads them; it never builds
// geometry at run time. Colors are stored per vertex with the widely used
// "v x y z r g b" extension (Blender, MeshLab and others read it), so no
// .mtl material file or texture is needed.
#pragma once

#include <string>

#include "render/mesh.hpp"

namespace tr {

// Loads a triangle or polygon OBJ file into `out` (polygons are fan
// triangulated). Supports "v" with or without color, "vn", and faces written
// as v, v/t, v//n or v/t/n, including negative indices. Faces without normals
// get flat face normals. Returns false and fills `error` on failure.
bool loadObj(const std::string& path, Mesh& out, std::string* error = nullptr);

// Writes `mesh` as an OBJ file with per-vertex colors and normals.
bool saveObj(const Mesh& mesh, const std::string& path, const std::string& header);

}  // namespace tr
