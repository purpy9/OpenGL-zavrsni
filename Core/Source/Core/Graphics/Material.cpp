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

    for (int i = 0; i < 6; ++i) {
        glActiveTexture(GL_TEXTURE0 + i);
        glBindTexture(GL_TEXTURE_2D, 0);
    }

    // ---> THE FIX: Hardcode the slots so textures never cross-contaminate! <---
    if (data.useAlbedoTexture && albedoTexture) {
        albedoTexture->Bind(0);
        shader->SetInt("uAlbedoTexture", 0);
    }
    if (data.useNormalTexture && normalTexture) {
        normalTexture->Bind(1);
        shader->SetInt("uNormalTexture", 1);
    }
    if (data.useMetallicTexture && metallicTexture) {
        metallicTexture->Bind(2);
        shader->SetInt("uMetallicTexture", 2);
    }
    if (data.useRoughnessTexture && roughnessTexture) {
        roughnessTexture->Bind(3);
        shader->SetInt("uRoughnessTexture", 3);
    }
    if (data.useAOTexture && aoTexture) {
        aoTexture->Bind(4);
        shader->SetInt("uAOTexture", 4);
    }
    if (data.useEmissiveTexture && emissiveTexture) {
        emissiveTexture->Bind(5);
        shader->SetInt("uEmissiveTexture", 5);
    }

    // Set material uniforms
    shader->SetVec4("uAlbedoColor", data.albedoColor);
    shader->SetVec3("uEmissiveColor", data.emissiveColor);
    shader->SetFloat("uMetallic", data.metallic);
    shader->SetFloat("uRoughness", data.roughness);
    shader->SetFloat("uAO", data.ao);
    shader->SetFloat("uEmissiveStrength", data.emissiveStrength);
    shader->SetFloat("uNormalStrength", data.normalStrength);
    shader->SetFloat("uAlphaCutoff", data.alphaCutoff);
    shader->SetVec2("uUVTiling", data.uvTiling);
    shader->SetInt("uUseAlphaCutoff", data.useAlphaCutoff ? 1 : 0);

    // Set texture flags
    shader->SetInt("uUseAlbedoTexture", data.useAlbedoTexture ? 1 : 0);
    shader->SetInt("uUseNormalTexture", data.useNormalTexture ? 1 : 0);
    shader->SetInt("uUseMetallicTexture", data.useMetallicTexture ? 1 : 0);
    shader->SetInt("uUseRoughnessTexture", data.useRoughnessTexture ? 1 : 0);
    shader->SetInt("uUseAOTexture", data.useAOTexture ? 1 : 0);
    shader->SetInt("uUseEmissiveTexture", data.useEmissiveTexture ? 1 : 0);

    if (data.doubleSided) {
        glDisable(GL_CULL_FACE); // Draw both sides (fixes inside-out models / leaves)
    }
    else {
        glEnable(GL_CULL_FACE);  // Hide back faces (standard AAA performance)
        glCullFace(GL_BACK);
    }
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