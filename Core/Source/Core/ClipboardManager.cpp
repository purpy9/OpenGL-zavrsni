#include "ClipboardManager.h"
#include "Core/Stage.h"
#include "Core/Entity.h"
#include "Core/TransformModule.h"
#include "Core/RenderModule.h"
#include "Core/LightModule.h"
#include "Core/Material.h"
#include "Core/Model.h"
#include "Core/Shader.h"
#include <algorithm>
#include <unordered_set>
#include <unordered_map>
#include <optional>

EntitySnapshot ClipboardManager::CreateSnapshot(Entity* entity, Stage& stage) {
    EntitySnapshot snapshot;
    snapshot.name = entity->GetName();

    if (auto* transform = entity->GetModule<TransformModule>()) {
        snapshot.transform.position = transform->GetPosition();
        snapshot.transform.rotation = transform->GetRotation();
        snapshot.transform.scale = transform->GetScale();
        snapshot.transform.parent = transform->Parent;
    }

    if (auto* renderModule = entity->GetModule<RenderModule>()) {
        EntitySnapshot::RenderData renderData;
        renderData.visible = renderModule->visible;

        if (renderModule->model) {
            renderData.modelPath = renderModule->model->GetPath();
        }

        if (renderModule->material) {
            auto& matData = renderModule->material->data;
            renderData.material.albedoColor = matData.albedoColor;
            renderData.material.emissiveColor = matData.emissiveColor;
            renderData.material.metallic = matData.metallic;
            renderData.material.roughness = matData.roughness;
            renderData.material.ao = matData.ao;
            renderData.material.normalStrength = matData.normalStrength;
            renderData.material.emissiveStrength = matData.emissiveStrength;
            renderData.material.alphaCutoff = matData.alphaCutoff;
            renderData.material.doubleSided = matData.doubleSided;

            renderData.material.albedoTexture = matData.albedoTexture;
            renderData.material.normalTexture = matData.normalTexture;
            renderData.material.metallicTexture = matData.metallicTexture;
            renderData.material.roughnessTexture = matData.roughnessTexture;
            renderData.material.aoTexture = matData.aoTexture;
            renderData.material.emissiveTexture = matData.emissiveTexture;

            renderData.material.useAlbedoTexture = matData.useAlbedoTexture;
            renderData.material.useNormalTexture = matData.useNormalTexture;
            renderData.material.useMetallicTexture = matData.useMetallicTexture;
            renderData.material.useRoughnessTexture = matData.useRoughnessTexture;
            renderData.material.useAOTexture = matData.useAOTexture;
            renderData.material.useEmissiveTexture = matData.useEmissiveTexture;
        }

        snapshot.renderModule = renderData;
    }

    if (auto* lightModule = entity->GetModule<LightModule>()) {
        EntitySnapshot::LightData lightData;
        lightData.type = static_cast<int>(lightModule->type);
        lightData.color = lightModule->color;
        lightData.intensity = lightModule->intensity;
        lightData.constant = lightModule->constant;
        lightData.linear = lightModule->linear;
        lightData.quadratic = lightModule->quadratic;
        lightData.enabled = lightModule->enabled;

        snapshot.lightModule = lightData;
    }

    return snapshot;
}

void ClipboardManager::CaptureHierarchy(Stage& stage, const std::vector<EntityID>& selectedEntities) {
    std::unordered_set<EntityID> selectedSet(selectedEntities.begin(), selectedEntities.end());
    std::unordered_map<EntityID, size_t> entityToIndex;

    m_clipboardData.entities.clear();
    m_clipboardData.parentChildRelations.clear();
    m_clipboardData.originalEntityIDs.clear();

    for (EntityID id : selectedEntities) {
        Entity* entity = stage.GetEntity(id);
        if (!entity) continue;

        size_t index = m_clipboardData.entities.size();
        entityToIndex[id] = index;
        m_clipboardData.entities.push_back(CreateSnapshot(entity, stage));
        m_clipboardData.originalEntityIDs.push_back(id);
    }

    for (size_t i = 0; i < selectedEntities.size(); ++i) {
        Entity* entity = stage.GetEntity(selectedEntities[i]);
        if (!entity) continue;

        auto* transform = entity->GetModule<TransformModule>();
        if (!transform) continue;

        for (EntityID childId : transform->Children) {
            if (selectedSet.find(childId) != selectedSet.end()) {
                size_t parentIndex = i;
                size_t childIndex = entityToIndex[childId];
                m_clipboardData.parentChildRelations.push_back({ parentIndex, childIndex });
            }
        }
    }
}

void ClipboardManager::Copy(Stage& stage, const std::vector<EntityID>& selectedEntities) {
    if (selectedEntities.empty()) return;

    CaptureHierarchy(stage, selectedEntities);
    m_clipboardData.isCut = false;
}

void ClipboardManager::Cut(Stage& stage, std::vector<EntityID>& selectedEntities) {
    if (selectedEntities.empty()) return;

    CaptureHierarchy(stage, selectedEntities);
    m_clipboardData.isCut = true;
}

void ClipboardManager::ClearCutData() {
    m_clipboardData.entities.clear();
    m_clipboardData.parentChildRelations.clear();
    m_clipboardData.originalEntityIDs.clear();
    m_clipboardData.isCut = false;
}

Entity* ClipboardManager::RestoreEntity(Stage& stage, const EntitySnapshot& snapshot,
    std::unordered_map<std::string, std::shared_ptr<Model>>& modelCache,
    std::shared_ptr<Shader> mainShader) {
    Entity* newEntity = stage.CreateEntity(snapshot.name + " Copy");

    if (auto* transform = newEntity->GetModule<TransformModule>()) {
        transform->SetPosition(snapshot.transform.position + glm::vec3(0.5f, 0.5f, 0.5f));
        transform->SetRotation(snapshot.transform.rotation);
        transform->SetScale(snapshot.transform.scale);
    }

    if (snapshot.renderModule.has_value()) {
        const auto& renderData = snapshot.renderModule.value();
        auto& renderModule = newEntity->AddModule<RenderModule>();
        renderModule.visible = renderData.visible;

        renderModule.material = std::make_shared<Material>();
        renderModule.material->shader = mainShader;
        auto& matData = renderModule.material->data;

        matData.albedoColor = renderData.material.albedoColor;
        matData.emissiveColor = renderData.material.emissiveColor;
        matData.metallic = renderData.material.metallic;
        matData.roughness = renderData.material.roughness;
        matData.ao = renderData.material.ao;
        matData.normalStrength = renderData.material.normalStrength;
        matData.emissiveStrength = renderData.material.emissiveStrength;
        matData.alphaCutoff = renderData.material.alphaCutoff;
        matData.doubleSided = renderData.material.doubleSided;

        matData.albedoTexture = renderData.material.albedoTexture;
        matData.normalTexture = renderData.material.normalTexture;
        matData.metallicTexture = renderData.material.metallicTexture;
        matData.roughnessTexture = renderData.material.roughnessTexture;
        matData.aoTexture = renderData.material.aoTexture;
        matData.emissiveTexture = renderData.material.emissiveTexture;

        matData.useAlbedoTexture = renderData.material.useAlbedoTexture;
        matData.useNormalTexture = renderData.material.useNormalTexture;
        matData.useMetallicTexture = renderData.material.useMetallicTexture;
        matData.useRoughnessTexture = renderData.material.useRoughnessTexture;
        matData.useAOTexture = renderData.material.useAOTexture;
        matData.useEmissiveTexture = renderData.material.useEmissiveTexture;

        renderModule.material->LoadTextures();

        if (!renderData.modelPath.empty() && modelCache.find(renderData.modelPath) != modelCache.end()) {
            renderModule.model = modelCache[renderData.modelPath];
        }
    }

    if (snapshot.lightModule.has_value()) {
        const auto& lightData = snapshot.lightModule.value();
        auto& lightModule = newEntity->AddModule<LightModule>();
        lightModule.type = static_cast<LightType>(lightData.type);
        lightModule.color = lightData.color;
        lightModule.intensity = lightData.intensity;
        lightModule.constant = lightData.constant;
        lightModule.linear = lightData.linear;
        lightModule.quadratic = lightData.quadratic;
        lightModule.enabled = lightData.enabled;
    }

    return newEntity;
}

std::vector<EntityID> ClipboardManager::Paste(Stage& stage,
    std::unordered_map<std::string, std::shared_ptr<Model>>& modelCache,
    std::shared_ptr<Shader> mainShader) {
    if (m_clipboardData.entities.empty()) {
        return {};
    }

    std::vector<EntityID> newEntityIDs;
    std::unordered_map<size_t, EntityID> oldIndexToNewID;

    for (size_t i = 0; i < m_clipboardData.entities.size(); ++i) {
        Entity* newEntity = RestoreEntity(stage, m_clipboardData.entities[i], modelCache, mainShader);
        newEntityIDs.push_back(newEntity->GetId());
        oldIndexToNewID[i] = newEntity->GetId();
    }

    for (const auto& [parentIndex, childIndex] : m_clipboardData.parentChildRelations) {
        EntityID parentID = oldIndexToNewID[parentIndex];
        EntityID childID = oldIndexToNewID[childIndex];
        stage.SetParent(childID, parentID);
    }

    if (m_clipboardData.isCut) {
        for (EntityID id : m_clipboardData.originalEntityIDs) {
            stage.DeleteEntity(id);
        }
        ClearCutData();
    }

    return newEntityIDs;
}