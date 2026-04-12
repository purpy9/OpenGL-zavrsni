#include "MaterialLoader.h"

#include "../Engine/Logger.h"

#include <fstream>
#include <filesystem>

namespace fs = std::filesystem;

std::shared_ptr<Asset> MaterialLoader::load(const std::string& path) {
    auto materialAsset = std::make_shared<MaterialAsset>();
    materialAsset->path = path;

    auto materialDataOpt = loadMaterialData(path);
    if (materialDataOpt.has_value()) {
        materialAsset->materialData = std::move(materialDataOpt.value());
        MANGO_CORE_INFO << "Successfully loaded material: " << path;
        return materialAsset;
    }

    MANGO_CORE_ERROR << "Failed to load material: " << path;
    return nullptr;
}

bool MaterialLoader::saveMaterial(const std::string& path, const MaterialData& materialData) {
    MANGO_CORE_WARN << "JSON saving disabled temporarily.";
    return false;
}

std::optional<MaterialData> MaterialLoader::loadMaterialData(const std::string& path) {
    MANGO_CORE_WARN << "JSON loading disabled temporarily.";
    return std::nullopt;
}