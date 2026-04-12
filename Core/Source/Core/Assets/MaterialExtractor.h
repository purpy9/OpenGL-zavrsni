#ifndef MATERIALEXTRACTOR_H
#define MATERIALEXTRACTOR_H

#include "Asset.h"
#include "MaterialLoader.h"
#include "ModelAsset.h"
#include "../Graphics/Material.h"

#include <string>
#include <filesystem>

namespace fs = std::filesystem;

class MaterialExtractor {
public:
    // Extract and save materials from a ModelAsset
    static void ExtractAndSaveMaterials(const ModelAsset& modelAsset, const std::string& modelPath);

    // Convert ModelAsset::MaterialInfo to MaterialData
    static MaterialData ConvertToMaterialData(const ModelAsset::MaterialInfo& matInfo);

    // Resolve texture path relative to model file
    static std::string ResolveTexturePath(const std::string& modelPath, const std::string& texturePath);

    // Copy texture to assets folder if not already there
    static std::string EnsureTextureInAssets(const std::string& texturePath);

    // Generate material file path
    static std::string GenerateMaterialPath(const std::string& modelPath, const std::string& materialName, int index);
};

#endif