// model_library.hpp - Loads the predefined .obj models once and shares them.
//
// Models are identified by their path inside assets/models, without the
// extension, e.g. "escenario/palma_1" or "personajes/brinco/cabeza". Each file
// is read from disk the first time it is requested; every later request
// returns the same mesh, so a model placed 12 times is stored only once and
// each placement is just a transformation matrix (instancing).
#pragma once

#include <memory>
#include <string>
#include <unordered_map>

#include "render/mesh.hpp"

namespace tr {

class ModelLibrary {
public:
    // Finds the assets folder. Throws std::runtime_error if it is missing.
    ModelLibrary();

    // Returns the model, loading it on first use. Throws std::runtime_error
    // (with the file name) if the file is missing or invalid.
    const Mesh& get(const std::string& name);

    const std::string& directory() const { return dir_; }
    size_t loadedCount() const { return meshes_.size(); }

private:
    std::string dir_;
    std::unordered_map<std::string, std::unique_ptr<Mesh>> meshes_;
};

}  // namespace tr
