#include "MaterialLoader.h"
#include <fstream>
#include <iostream>
#include <filesystem>

namespace fs = std::filesystem;

std::shared_ptr<Asset> MaterialLoader::load(const std::string& path) {
    auto materialAsset = std::make_shared<MaterialAsset>();
    materialAsset->path = path;

    auto materialDataOpt = loadMaterialData(path);
    if (materialDataOpt.has_value()) {
        materialAsset->materialData = std::move(materialDataOpt.value());
        std::cout << "Successfully loaded material: " << path << std::endl;
        return materialAsset;
    }

    std::cerr << "Failed to load material: " << path << std::endl;
    return nullptr;
}

bool MaterialLoader::saveMaterial(const std::string& path, const MaterialData& materialData) {
    // Temporarily disabled while we switch JSON libraries
    std::cerr << "JSON saving disabled temporarily." << std::endl;
    return false;
}

std::optional<MaterialData> MaterialLoader::loadMaterialData(const std::string& path) {
    // Temporarily disabled while we switch JSON libraries
    std::cerr << "JSON loading disabled temporarily." << std::endl;
    return std::nullopt;
}