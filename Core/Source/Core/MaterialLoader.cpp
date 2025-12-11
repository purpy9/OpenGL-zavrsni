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
    try {
        // Ensure directory exists
        fs::path filePath(path);
        if (filePath.has_parent_path()) {
            fs::create_directories(filePath.parent_path());
        }

        // Serialize to JSON using glaze
        auto result = glz::write_json(materialData);

        if (!result) {
            std::cerr << "Failed to serialize material data" << std::endl;
            return false;
        }

        std::string jsonStr = result.value();

        // Write to file with pretty formatting
        std::ofstream file(path);
        if (!file.is_open()) {
            std::cerr << "Failed to open file for writing: " << path << std::endl;
            return false;
        }

        // Pretty print the JSON
        std::string prettyJson = glz::prettify_json(jsonStr);
        file << prettyJson;
        file.close();

        std::cout << "Saved material to: " << path << std::endl;
        return true;

    }
    catch (const std::exception& e) {
        std::cerr << "Error saving material: " << e.what() << std::endl;
        return false;
    }
}

std::optional<MaterialData> MaterialLoader::loadMaterialData(const std::string& path) {
    try {
        std::ifstream file(path);
        if (!file.is_open()) {
            std::cerr << "Failed to open material file: " << path << std::endl;
            return std::nullopt;
        }

        // Read entire file
        std::string jsonStr((std::istreambuf_iterator<char>(file)),
            std::istreambuf_iterator<char>());
        file.close();

        // Deserialize using glaze
        MaterialData materialData;
        auto error = glz::read_json(materialData, jsonStr);

        if (error) {
            std::cerr << "Failed to parse material JSON" << std::endl;
            return std::nullopt;
        }

        return materialData;

    }
    catch (const std::exception& e) {
        std::cerr << "Error loading material: " << e.what() << std::endl;
        return std::nullopt;
    }
}