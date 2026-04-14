#ifndef MATERIALLOADER_H
#define MATERIALLOADER_H

#include "IAssetLoader.h"
#include "../Graphics/Material.h"

struct MaterialAsset : public Asset {
    MaterialData materialData;
};

class MaterialLoader : public IAssetLoader {
public:
    std::shared_ptr<Asset> load(const std::string& path) override;
    std::vector<const char*> getSupportedExtensions() const override {
        return { "mat", "material", "json" };
    }

    // Save material to file
    static bool saveMaterial(const std::string& path, const MaterialData& materialData);

    // Load material from file
    static std::optional<MaterialData> loadMaterialData(const std::string& path);
};

#endif