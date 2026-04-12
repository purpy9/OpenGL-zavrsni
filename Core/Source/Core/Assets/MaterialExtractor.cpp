#include "MaterialExtractor.h"

#include "../Assets/ModelAsset.h"
#include "../Engine/Logger.h"

void MaterialExtractor::ExtractAndSaveMaterials(const ModelAsset& modelAsset, const std::string& modelPath) {
    // NOTE: You need to add a 'materials' member to ModelAsset class
    // For now, this assumes ModelAsset has: std::vector<MaterialInfo> materials;

    if (modelAsset.materials.empty()) {
        MANGO_CORE_ERROR << "No materials to extract from: " << modelPath << "\n";
        return;
    }

    fs::path materialsDir = "assets/materials";
    fs::create_directories(materialsDir);

    for (size_t i = 0; i < modelAsset.materials.size(); ++i) {
        const ModelAsset::MaterialInfo& matInfo = modelAsset.materials[i];

        // Convert to MaterialData
        MaterialData matData = ConvertToMaterialData(matInfo);

        // Resolve texture paths - FIXED: Pass both modelPath and texture path
        if (!matInfo.albedoTexture.empty()) {
            std::string resolvedPath = ResolveTexturePath(modelPath, matInfo.albedoTexture);
            matData.albedoTexture = EnsureTextureInAssets(resolvedPath);
            matData.useAlbedoTexture = !matData.albedoTexture.empty();
        }

        if (!matInfo.normalTexture.empty()) {
            std::string resolvedPath = ResolveTexturePath(modelPath, matInfo.normalTexture);
            matData.normalTexture = EnsureTextureInAssets(resolvedPath);
            matData.useNormalTexture = !matData.normalTexture.empty();
        }

        if (!matInfo.metallicTexture.empty()) {
            std::string resolvedPath = ResolveTexturePath(modelPath, matInfo.metallicTexture);
            matData.metallicTexture = EnsureTextureInAssets(resolvedPath);
            matData.useMetallicTexture = !matData.metallicTexture.empty();
        }

        if (!matInfo.roughnessTexture.empty()) {
            std::string resolvedPath = ResolveTexturePath(modelPath, matInfo.roughnessTexture);
            matData.roughnessTexture = EnsureTextureInAssets(resolvedPath);
            matData.useRoughnessTexture = !matData.roughnessTexture.empty();
        }

        if (!matInfo.aoTexture.empty()) {
            std::string resolvedPath = ResolveTexturePath(modelPath, matInfo.aoTexture);
            matData.aoTexture = EnsureTextureInAssets(resolvedPath);
            matData.useAOTexture = !matData.aoTexture.empty();
        }

        if (!matInfo.emissiveTexture.empty()) {
            std::string resolvedPath = ResolveTexturePath(modelPath, matInfo.emissiveTexture);
            matData.emissiveTexture = EnsureTextureInAssets(resolvedPath);
            matData.useEmissiveTexture = !matData.emissiveTexture.empty();
        }

        // Generate material file path
        std::string materialPath = GenerateMaterialPath(modelPath, matData.name, static_cast<int>(i));

        // Save material
        if (MaterialLoader::saveMaterial(materialPath, matData)) {
            MANGO_CORE_INFO << "Extracted and saved material: " << materialPath << "\n";
        }
    }
}

MaterialData MaterialExtractor::ConvertToMaterialData(const ModelAsset::MaterialInfo& matInfo) {
    MaterialData matData;
    matData.name = matInfo.name.empty() ? "Material" : matInfo.name;
    matData.albedoColor = matInfo.albedoColor;
    matData.emissiveColor = matInfo.emissiveColor;
    matData.metallic = matInfo.metallic;
    matData.roughness = matInfo.roughness;
    matData.ao = matInfo.ao;
    return matData;
}

std::string MaterialExtractor::ResolveTexturePath(const std::string& modelPath, const std::string& texturePath) {
    if (texturePath.empty()) return "";

    fs::path modelDir = fs::path(modelPath).parent_path();
    fs::path textureFile = fs::path(texturePath);

    // If texture path is absolute and exists, use it
    if (textureFile.is_absolute() && fs::exists(textureFile)) {
        return textureFile.string();
    }

    // Try relative to model file
    fs::path relativePath = modelDir / textureFile;
    if (fs::exists(relativePath)) {
        return fs::canonical(relativePath).string();
    }

    // Try just the filename in model directory
    fs::path filenameOnly = modelDir / textureFile.filename();
    if (fs::exists(filenameOnly)) {
        return fs::canonical(filenameOnly).string();
    }

    MANGO_CORE_ERROR << "Could not resolve texture: " << texturePath << "\n";
    return "";
}

std::string MaterialExtractor::EnsureTextureInAssets(const std::string& texturePath) {
    if (texturePath.empty() || !fs::exists(texturePath)) {
        return "";
    }

    try {
        fs::path sourcePath = fs::canonical(texturePath);
        fs::path assetsPath = fs::canonical("assets");

        // Check if texture is already in assets folder
        std::string sourceStr = sourcePath.string();
        std::string assetsStr = assetsPath.string();

        if (sourceStr.find(assetsStr) == 0) {
            // Already in assets, return relative path
            return sourcePath.string();
        }

        // Copy to assets/textures/
        fs::path texturesDir = "assets/textures";
        fs::create_directories(texturesDir);

        fs::path targetPath = texturesDir / sourcePath.filename();

        if (!fs::exists(targetPath)) {
            fs::copy_file(sourcePath, targetPath, fs::copy_options::overwrite_existing);
            MANGO_CORE_INFO << "Copied texture to: " << targetPath << "\n";
        }

        return targetPath.string();
    }
    catch (const fs::filesystem_error& e) {
        MANGO_CORE_ERROR << "Failed to copy texture: " << e.what() << "\n";
        return texturePath; // Return original path as fallback
    }
}

std::string MaterialExtractor::GenerateMaterialPath(const std::string& modelPath, const std::string& materialName, int index) {
    fs::path modelFile = fs::path(modelPath).stem(); // Get filename without extension
    std::string safeName = materialName;

    // Replace invalid characters
    std::replace(safeName.begin(), safeName.end(), ' ', '_');
    std::replace(safeName.begin(), safeName.end(), '/', '_');
    std::replace(safeName.begin(), safeName.end(), '\\', '_');

    if (safeName.empty()) {
        safeName = "Material_" + std::to_string(index);
    }

    std::string filename = modelFile.string() + "_" + safeName + ".mat";
    return (fs::path("assets/materials") / filename).string();
}