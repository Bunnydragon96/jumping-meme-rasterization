#include "scene/model_library.hpp"

#include <stdexcept>

#include "core/assets.hpp"
#include "render/obj_io.hpp"

namespace tr {

ModelLibrary::ModelLibrary() : dir_(assets::directory()) {
    if (dir_.empty())
        throw std::runtime_error("No se encontro la carpeta 'assets' con los modelos .obj. Se busco en:\n" +
                                 assets::searchedPlaces() +
                                 "Use --assets CARPETA o la variable de entorno BRINCO_ASSETS.");
}

const Mesh& ModelLibrary::get(const std::string& name) {
    auto it = meshes_.find(name);
    if (it != meshes_.end()) return *it->second;
    auto mesh = std::make_unique<Mesh>();
    std::string error;
    if (!loadObj(dir_ + "/models/" + name + ".obj", *mesh, &error))
        throw std::runtime_error("No se pudo cargar el modelo '" + name + "': " + error);
    return *meshes_.emplace(name, std::move(mesh)).first->second;
}

}  // namespace tr
