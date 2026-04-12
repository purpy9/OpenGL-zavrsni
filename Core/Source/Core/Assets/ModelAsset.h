#ifndef MODELASSET_H
#define MODELASSET_H

#include "Asset.h"
#include <vector>
#include <string>
#include <glm.hpp>

#define GLM_ENABLE_EXPERIMENTAL
#include <gtx/hash.hpp>

struct ModelAsset : public Asset {
    struct Vertex {
        glm::vec3 Position;
        glm::vec3 Normal;
        glm::vec2 TexCoords;

        bool operator<(const Vertex& other) const {
            if (Position.x != other.Position.x) return Position.x < other.Position.x;
            if (Position.y != other.Position.y) return Position.y < other.Position.y;
            if (Position.z != other.Position.z) return Position.z < other.Position.z;
            if (Normal.x != other.Normal.x) return Normal.x < other.Normal.x;
            if (Normal.y != other.Normal.y) return Normal.y < other.Normal.y;
            if (Normal.z != other.Normal.z) return Normal.z < other.Normal.z;
            if (TexCoords.x != other.TexCoords.x) return TexCoords.x < other.TexCoords.x;
            return TexCoords.y < other.TexCoords.y;
        }

        bool operator==(const Vertex& other) const {
            return Position == other.Position &&
                Normal == other.Normal &&
                TexCoords == other.TexCoords;
        }
    };

    struct Mesh {
        std::string name;
        std::vector<Vertex> vertices;
        std::vector<uint32_t> indices;
        int materialIndex = -1;
    };

    struct MaterialInfo {
        std::string name;
        std::string albedoTexture;
        std::string normalTexture;
        std::string metallicTexture;
        std::string roughnessTexture;
        std::string aoTexture;
        std::string emissiveTexture;

        glm::vec4 albedoColor = glm::vec4(1.0f);
        glm::vec3 emissiveColor = glm::vec3(0.0f);
        float metallic = 0.0f;
        float roughness = 0.5f;
        float ao = 1.0f;
    };

    std::vector<Mesh> meshes;
    std::vector<MaterialInfo> materials;
    std::vector<std::string> materialPaths;
};

// Hash specialization
namespace std {
    template<>
    struct hash<ModelAsset::Vertex> {
        size_t operator()(const ModelAsset::Vertex& v) const noexcept {
            size_t h1 = hash<glm::vec3>()(v.Position);
            size_t h2 = hash<glm::vec3>()(v.Normal);
            size_t h3 = hash<glm::vec2>()(v.TexCoords);

            size_t seed = h1;
            seed ^= h2 + 0x9e3779b9 + (seed << 6) + (seed >> 2);
            seed ^= h3 + 0x9e3779b9 + (seed << 6) + (seed >> 2);
            return seed;
        }
    };
}

#endif //!MODELASSET_H