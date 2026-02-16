#ifndef CLIPBOARDMANAGER_H
#define CLIPBOARDMANAGER_H

#include "Types.h"
#include <optional>
#include <vector>
#include <memory>
#include <unordered_map>
#include <string>
#include <glm.hpp>
#include <gtc/quaternion.hpp>

class Stage;
class Entity;
class Model;
class Shader;

struct EntitySnapshot {
	std::string name;

    struct TransformData {
        glm::vec3 position;
        glm::quat rotation;
        glm::vec3 scale;
        EntityID parent;
    };
    TransformData transform;

    struct RenderData {
        std::string modelPath;
        bool visible;

        struct MaterialData {
            glm::vec4 albedoColor;
            glm::vec3 emissiveColor;
            float metallic;
            float roughness;
            float ao;
            float normalStrength;
            float emissiveStrength;
            float alphaCutoff;
            bool doubleSided;

            std::string albedoTexture;
            std::string normalTexture;
            std::string metallicTexture;
            std::string roughnessTexture;
            std::string aoTexture;
            std::string emissiveTexture;

            bool useAlbedoTexture;
            bool useNormalTexture;
            bool useMetallicTexture;
            bool useRoughnessTexture;
            bool useAOTexture;
            bool useEmissiveTexture;
        } material;
    };
    std::optional<RenderData> renderModule;

    struct LightData {
        int type;
        glm::vec3 color;
        float intensity;
        float constant;
        float linear;
        float quadratic;
        bool enabled;
    };
    std::optional<LightData> lightModule;
};

struct ClipboardData {
    std::vector<EntitySnapshot> entities;
    std::vector<std::pair<size_t, size_t>> parentChildRelations;
    bool isCut = false;
    std::vector<EntityID> originalEntityIDs;
};

class ClipboardManager
{
public:
    void Copy(Stage& stage, const std::vector<EntityID>& selectedEntities);
    void Cut(Stage& stage, std::vector<EntityID>& selectedEntities);
    std::vector<EntityID> Paste(Stage& stage,
        std::unordered_map<std::string, std::shared_ptr<Model>>& modelCache,
        std::shared_ptr<Shader> mainShader);
    bool HasData() const { return !m_clipboardData.entities.empty(); }
    bool IsCut() const { return m_clipboardData.isCut; }
    void ClearCutData();


private:
    ClipboardData m_clipboardData;

    EntitySnapshot CreateSnapshot(Entity* entity, Stage& stage);
    Entity* RestoreEntity(Stage& stage, const EntitySnapshot& snapshot,
        std::unordered_map<std::string, std::shared_ptr<Model>>& modelCache,
        std::shared_ptr<Shader> mainShader);
    void CaptureHierarchy(Stage& stage, const std::vector<EntityID>& selectedEntities);
};

#endif // !CLIPBOARDMANAGER_H