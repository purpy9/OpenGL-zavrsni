#ifndef ASSET_H
#define ASSET_H

#include <string>
#include <vector>
#include <memory>
#include <tuple> 
#include <glm.hpp>

#define GLM_ENABLE_EXPERIMENTAL
#include <gtx/hash.hpp>

#include "Material.h"

struct Asset {
    virtual ~Asset() = default;
    std::string path;
};

struct ModelAsset : public Asset {
    struct Vertex {
        glm::vec3 Position;
        glm::vec3 Normal;
        glm::vec2 TexCoords;

        bool operator<(const Vertex& other) const {
            // Compare each component individually instead of using tie with mixed types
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
        int materialIndex = -1; // Index into materials array
    };

    struct MaterialInfo {
        std::string name;

        // Texture paths (relative to model file)
        std::string albedoTexture;
        std::string normalTexture;
        std::string metallicTexture;
        std::string roughnessTexture;
        std::string aoTexture;
        std::string emissiveTexture;

        // PBR values
        glm::vec4 albedoColor = glm::vec4(1.0f);
        glm::vec3 emissiveColor = glm::vec3(0.0f);
        float metallic = 0.0f;
        float roughness = 0.5f;
        float ao = 1.0f;
    };

    std::vector<Mesh> meshes;

    // ADDED: Materials extracted from the model file
    std::vector<MaterialInfo> materials;

    std::vector<std::string> materialPaths; // Paths to saved material files
};

// Hash specialization for ModelAsset::Vertex
namespace std {
    template<>
    struct hash<ModelAsset::Vertex> {
        size_t operator()(const ModelAsset::Vertex& v) const noexcept {
            size_t h1 = hash<glm::vec3>()(v.Position);
            size_t h2 = hash<glm::vec3>()(v.Normal);
            size_t h3 = hash<glm::vec2>()(v.TexCoords);

            // Optimized hash combining
            size_t seed = h1;
            seed ^= h2 + 0x9e3779b9 + (seed << 6) + (seed >> 2);
            seed ^= h3 + 0x9e3779b9 + (seed << 6) + (seed >> 2);
            return seed;
        }
    };
}

struct TextureAsset : public Asset {
    int width = 0;
    int height = 0;
    int channels = 0;
    unsigned char* data = nullptr;
};

struct SoundAsset : public Asset {
    uint32_t sampleRate = 0;
    uint32_t channels = 0;
    uint64_t frameCount = 0;
    std::vector<float> pcmFrames;
};

template<typename T>
struct AssetLoadedEvent {
    std::shared_ptr<T> asset;
};

#endif