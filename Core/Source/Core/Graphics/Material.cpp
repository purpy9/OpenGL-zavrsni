#include "Material.h"

#include "../Engine/Logger.h"

#include <filesystem>

namespace fs = std::filesystem;

Material::Material(const MaterialData& materialData) : data(materialData) {
    LoadTextures();
}

void Material::LoadTextures() {
    // Load albedo texture
    if (!data.albedoTexture.empty() && fs::exists(data.albedoTexture)) {
        try {
            albedoTexture = std::make_shared<Texture>(data.albedoTexture, TextureType::Albedo);
            data.useAlbedoTexture = true;
        }
        catch (const std::exception& e) {
            MANGO_CORE_ERROR << "Failed to load albedo texture: " << e.what() << "\n";
            data.useAlbedoTexture = false;
        }
    }

    // Load normal texture
    if (!data.normalTexture.empty() && fs::exists(data.normalTexture)) {
        try {
            normalTexture = std::make_shared<Texture>(data.normalTexture, TextureType::Normal);
            data.useNormalTexture = true;
        }
        catch (const std::exception& e) {
            MANGO_CORE_ERROR << "Failed to load normal texture: " << e.what() << "\n";
            data.useNormalTexture = false;
        }
    }

    // Load metallic texture
    if (!data.metallicTexture.empty() && fs::exists(data.metallicTexture)) {
        try {
            metallicTexture = std::make_shared<Texture>(data.metallicTexture, TextureType::Metallic);
            data.useMetallicTexture = true;
        }
        catch (const std::exception& e) {
            MANGO_CORE_ERROR << "Failed to load metallic texture: " << e.what() << "\n";
            data.useMetallicTexture = false;
        }
    }

    // Load roughness texture
    if (!data.roughnessTexture.empty() && fs::exists(data.roughnessTexture)) {
        try {
            roughnessTexture = std::make_shared<Texture>(data.roughnessTexture, TextureType::Roughness);
            data.useRoughnessTexture = true;
        }
        catch (const std::exception& e) {
            MANGO_CORE_ERROR << "Failed to load roughness texture: " << e.what() << "\n";
            data.useRoughnessTexture = false;
        }
    }

    // Load AO texture
    if (!data.aoTexture.empty() && fs::exists(data.aoTexture)) {
        try {
            aoTexture = std::make_shared<Texture>(data.aoTexture, TextureType::AO);
            data.useAOTexture = true;
        }
        catch (const std::exception& e) {
            MANGO_CORE_ERROR << "Failed to load AO texture: " << e.what() << "\n";
            data.useAOTexture = false;
        }
    }

    // Load emissive texture
    if (!data.emissiveTexture.empty() && fs::exists(data.emissiveTexture)) {
        try {
            emissiveTexture = std::make_shared<Texture>(data.emissiveTexture, TextureType::Emissive);
            data.useEmissiveTexture = true;
        }
        catch (const std::exception& e) {
            MANGO_CORE_ERROR << "Failed to load emissive texture: " << e.what() << "\n";
            data.useEmissiveTexture = false;
        }
    }
}

void Material::Bind() const {
    if (!shader) return;

    shader->Use();

    // Bind textures
    int textureSlot = 0;

    if (data.useAlbedoTexture && albedoTexture) {
        albedoTexture->Bind(textureSlot);
        shader->SetInt("uAlbedoTexture", textureSlot++);
    }

    if (data.useNormalTexture && normalTexture) {
        normalTexture->Bind(textureSlot);
        shader->SetInt("uNormalTexture", textureSlot++);
    }

    if (data.useMetallicTexture && metallicTexture) {
        metallicTexture->Bind(textureSlot);
        shader->SetInt("uMetallicTexture", textureSlot++);
    }

    if (data.useRoughnessTexture && roughnessTexture) {
        roughnessTexture->Bind(textureSlot);
        shader->SetInt("uRoughnessTexture", textureSlot++);
    }

    if (data.useAOTexture && aoTexture) {
        aoTexture->Bind(textureSlot);
        shader->SetInt("uAOTexture", textureSlot++);
    }

    if (data.useEmissiveTexture && emissiveTexture) {
        emissiveTexture->Bind(textureSlot);
        shader->SetInt("uEmissiveTexture", textureSlot++);
    }

    // Set material uniforms
    shader->SetVec4("uAlbedoColor", data.albedoColor);
    shader->SetVec3("uEmissiveColor", data.emissiveColor);
    shader->SetFloat("uMetallic", data.metallic);
    shader->SetFloat("uRoughness", data.roughness);
    shader->SetFloat("uAO", data.ao);
    shader->SetFloat("uEmissiveStrength", data.emissiveStrength);
    shader->SetFloat("uNormalStrength", data.normalStrength);

    // Set texture flags
    shader->SetInt("uUseAlbedoTexture", data.useAlbedoTexture ? 1 : 0);
    shader->SetInt("uUseNormalTexture", data.useNormalTexture ? 1 : 0);
    shader->SetInt("uUseMetallicTexture", data.useMetallicTexture ? 1 : 0);
    shader->SetInt("uUseRoughnessTexture", data.useRoughnessTexture ? 1 : 0);
    shader->SetInt("uUseAOTexture", data.useAOTexture ? 1 : 0);
    shader->SetInt("uUseEmissiveTexture", data.useEmissiveTexture ? 1 : 0);
}

void Material::UpdateData() {
    // Update texture paths from loaded textures
    if (albedoTexture) data.albedoTexture = albedoTexture->GetPath();
    if (normalTexture) data.normalTexture = normalTexture->GetPath();
    if (metallicTexture) data.metallicTexture = metallicTexture->GetPath();
    if (roughnessTexture) data.roughnessTexture = roughnessTexture->GetPath();
    if (aoTexture) data.aoTexture = aoTexture->GetPath();
    if (emissiveTexture) data.emissiveTexture = emissiveTexture->GetPath();
}