#ifndef MATERIAL_H
#define MATERIAL_H

#include "Shader.h"
#include "Texture.h"
#include <glm.hpp>
#include <memory>
#include <string>
#include <optional>

// Material data for serialization (paths only, no GPU resources)
struct MaterialData {
    std::string name = "Untitled Material";

    // PBR textures (stored as paths)
    std::string albedoTexture;
    std::string normalTexture;
    std::string metallicTexture;
    std::string roughnessTexture;
    std::string aoTexture;
    std::string emissiveTexture;

    // PBR parameters
    glm::vec4 albedoColor = glm::vec4(1.0f);
    glm::vec3 emissiveColor = glm::vec3(0.0f);
    float metallic = 0.0f;
    float roughness = 0.5f;
    float ao = 1.0f;
    float emissiveStrength = 0.0f;

    // ---> NEW: UV Tiling! <---
    glm::vec2 uvTiling = glm::vec2(1.0f, 1.0f);

    // Additional properties
    bool useAlbedoTexture = false;
    bool useNormalTexture = false;
    bool useMetallicTexture = false;
    bool useRoughnessTexture = false;
    bool useAOTexture = false;
    bool useEmissiveTexture = false;

    // ---> NEW: Safe Alpha Toggle! <---
    bool useAlphaCutoff = false;

    float normalStrength = 1.0f;
    float alphaCutoff = 0.5f;
    bool doubleSided = false;
};

// Runtime material with GPU resources
class Material {
public:
    Material() = default;
    explicit Material(const MaterialData& data);

    // Shader
    std::shared_ptr<Shader> shader = nullptr;

    // Material data (for serialization)
    MaterialData data;

    // GPU textures (loaded from paths in MaterialData)
    std::shared_ptr<Texture> albedoTexture;
    std::shared_ptr<Texture> normalTexture;
    std::shared_ptr<Texture> metallicTexture;
    std::shared_ptr<Texture> roughnessTexture;
    std::shared_ptr<Texture> aoTexture;
    std::shared_ptr<Texture> emissiveTexture;

    // Load textures from MaterialData paths
    void LoadTextures();

    // Bind all textures and set uniforms
    void Bind() const;

    // Update MaterialData from current state
    void UpdateData();
};

#endif