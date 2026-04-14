#include "MaterialLoader.h"
#include "../Engine/Logger.h"
#include "../Engine/TypeMeta.h"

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
    std::string buffer;

    // Write struct to JSON using Glaze
    auto err = glz::write_file_json(materialData, path, buffer);
    if (err) {
        MANGO_CORE_ERROR << "Glaze failed to save Material to: " << path;
        return false;
    }

    MANGO_CORE_INFO << "Successfully saved Material Asset: " << path;
    return true;
}

std::optional<MaterialData> MaterialLoader::loadMaterialData(const std::string& path) {
    if (!fs::exists(path)) {
        MANGO_CORE_WARN << "Material file does not exist: " << path;
        return std::nullopt;
    }

    MaterialData data;
    std::string buffer;

    // Read JSON into struct using Glaze
    auto err = glz::read_file_json(data, path, buffer);
    if (err) {
        MANGO_CORE_ERROR << "Glaze failed to parse Material JSON: " << path;
        return std::nullopt;
    }

    return data;
}