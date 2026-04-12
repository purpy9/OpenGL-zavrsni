#ifndef MATERIALLOADER_H
#define MATERIALLOADER_H

#include "IAssetLoader.h"
#include "../Graphics/Material.h"

//#include <glaze/glaze.hpp>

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

// Glaze reflection for glm types
//template <>
//struct glz::meta<glm::vec3> {
//    using T = glm::vec3;
//    static constexpr auto value = array(&T::x, &T::y, &T::z);
//};

//template <>
//struct glz::meta<glm::vec4> {
//    using T = glm::vec4;
//    static constexpr auto value = array(&T::x, &T::y, &T::z, &T::w);
//};

// Glaze reflection for MaterialData
//template <>
//struct glz::meta<MaterialData> {
//    using T = MaterialData;
//    static constexpr auto value = object(
//        "name", &T::name,
//        "albedoTexture", &T::albedoTexture,
//        "normalTexture", &T::normalTexture,
//        "metallicTexture", &T::metallicTexture,
//        "roughnessTexture", &T::roughnessTexture,
//        "aoTexture", &T::aoTexture,
//        "emissiveTexture", &T::emissiveTexture,
//        "albedoColor", &T::albedoColor,
//        "emissiveColor", &T::emissiveColor,
//        "metallic", &T::metallic,
//        "roughness", &T::roughness,
//        "ao", &T::ao,
//        "emissiveStrength", &T::emissiveStrength,
//        "useAlbedoTexture", &T::useAlbedoTexture,
//        "useNormalTexture", &T::useNormalTexture,
//        "useMetallicTexture", &T::useMetallicTexture,
//        "useRoughnessTexture", &T::useRoughnessTexture,
//        "useAOTexture", &T::useAOTexture,
//        "useEmissiveTexture", &T::useEmissiveTexture,
//        "normalStrength", &T::normalStrength,
//        "alphaCutoff", &T::alphaCutoff,
//        "doubleSided", &T::doubleSided
//    );
//};

#endif