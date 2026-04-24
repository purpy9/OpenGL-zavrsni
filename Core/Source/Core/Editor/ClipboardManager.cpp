#include "ClipboardManager.h"

#include "../Assets/AssetManager.h"
#include "../ECS/Stage.h"
#include "../ECS/Entity.h"
#include "../ECS/TransformModule.h"
#include "../ECS/RenderModule.h"
#include "../ECS/LightModule.h"
#include "../ECS/RigidBodyModule.h"
#include "../ECS/ColliderModule.h"
#include "../ECS/CameraModule.h"
#include "../ECS/AudioModules.h"
#include "../ECS/ScriptModule.h"
#include "../Engine/Logger.h"
#include "../Engine/TypeMeta.h"

#include <unordered_set>
#include <algorithm>
#include <functional>
#include <glaze/glaze.hpp>

struct ClipboardSaveData {
    std::vector<EntityDTO> entities;
    std::vector<std::pair<size_t, size_t>> parentChildRelations; // <parentIndex, childIndex>
};

template <>
struct glz::meta<ClipboardSaveData> {
    using T = ClipboardSaveData;
    static constexpr auto value = object("entities", &T::entities, "parentChildRelations", &T::parentChildRelations);
};

void ClipboardManager::Copy(Stage& stage, const std::vector<EntityID>& selectedEntities) {
    if (selectedEntities.empty()) return;
    m_isCut = false;
    CaptureHierarchy(stage, selectedEntities);
}

void ClipboardManager::Cut(Stage& stage, std::vector<EntityID>& selectedEntities) {
    if (selectedEntities.empty()) return;
    m_isCut = true;
    m_originalEntityIDs = selectedEntities;
    CaptureHierarchy(stage, selectedEntities);
    selectedEntities.clear();
}

void ClipboardManager::CaptureHierarchy(Stage& stage, const std::vector<EntityID>& selectedEntities) {
    ClipboardSaveData saveData;
    std::unordered_set<EntityID> processedEntities;
    std::unordered_map<EntityID, size_t> entityToIndex;

    std::function<void(EntityID)> captureEntity;

    captureEntity = [&](EntityID id) {
        if (processedEntities.count(id)) return;
        Entity* entity = stage.GetEntity(id);
        if (!entity) return;

        EntityDTO dto;
        dto.name = entity->GetName();

        if (auto* t = entity->GetModule<TransformModule>()) dto.transform = TransformDTO{ t->GetPosition(), t->GetRotation(), t->GetScale(), INVALID_ENTITY_ID };
        if (auto* r = entity->GetModule<RenderModule>()) {
            dto.render = RenderDTO();
            dto.render->modelPath = r->modelPath;
            dto.render->materialPath = r->materialPath;
            dto.render->visible = r->visible;
            dto.render->castsShadows = r->castsShadows;
            dto.render->receivesShadows = r->receivesShadows;
        }
        if (auto* l = entity->GetModule<LightModule>()) dto.light = LightDTO{ static_cast<int>(l->type), l->color, l->intensity, l->enabled, l->castShadows, l->radius, l->cutOff, l->outerCutOff };
        if (auto* rb = entity->GetModule<RigidBodyModule>()) dto.rigidBody = RigidBodyDTO{ static_cast<int>(rb->motionType), rb->mass, rb->friction, rb->restitution, rb->useCCD, rb->freezeRotX, rb->freezeRotY, rb->freezeRotZ };
        if (auto* bc = entity->GetModule<BoxColliderModule>()) dto.boxCollider = BoxColliderDTO{ bc->halfExtents, bc->offset, bc->isSensor };
        if (auto* sc = entity->GetModule<SphereColliderModule>()) dto.sphereCollider = SphereColliderDTO{ sc->radius, sc->offset, sc->isSensor };
        if (auto* cc = entity->GetModule<CapsuleColliderModule>()) dto.capsuleCollider = CapsuleColliderDTO{ cc->radius, cc->halfHeight, cc->offset, cc->isHorizontal, cc->isSensor };
        if (auto* mc = entity->GetModule<MeshColliderModule>()) dto.meshCollider = MeshColliderDTO{ mc->isSensor };
        if (auto* cam = entity->GetModule<CameraModule>()) dto.camera = CameraDTO{ cam->fov, cam->nearPlane, cam->farPlane, cam->isPrimary };
        if (auto* ar = entity->GetModule<AudioReceiverModule>()) dto.audioReceiver = AudioReceiverDTO{ ar->isActive };
        if (auto* as = entity->GetModule<AudioSourceModule>()) dto.audioSource = AudioSourceDTO{ as->audioFilePath, as->volume, as->pitch, as->loop, as->playOnAwake, as->isSpatial, as->minDistance, as->maxDistance };
        if (auto* sm = entity->GetModule<ScriptModule>()) dto.script = ScriptDTO{ sm->scriptPath };

        size_t currentIndex = saveData.entities.size();
        saveData.entities.push_back(dto);
        processedEntities.insert(id);
        entityToIndex[id] = currentIndex;

        if (auto* t = entity->GetModule<TransformModule>()) {
            for (EntityID childId : t->Children) {
                captureEntity(childId);
                if (entityToIndex.count(childId)) {
                    saveData.parentChildRelations.push_back({ currentIndex, entityToIndex[childId] });
                }
            }
        }
        };

    for (EntityID id : selectedEntities) {
        captureEntity(id);
    }

    auto err = glz::write_json(saveData, m_clipboardJSON);
    if (err) MANGO_CORE_ERROR << "Failed to write clipboard data to JSON!";
    else MANGO_CORE_INFO << "Copied " << saveData.entities.size() << " entities to clipboard.";
}

std::vector<EntityID> ClipboardManager::Paste(Stage& stage, AssetManager& assetManager, EntityID& pendingModelTracker) {
    std::vector<EntityID> newSelectedEntities;
    if (m_clipboardJSON.empty()) return newSelectedEntities;

    ClipboardSaveData loadData;
    auto err = glz::read_json(loadData, m_clipboardJSON);
    if (err) {
        MANGO_CORE_ERROR << "Failed to parse clipboard JSON!";
        return newSelectedEntities;
    }

    std::unordered_map<size_t, EntityID> indexToEntityID;

    for (size_t i = 0; i < loadData.entities.size(); ++i) {
        const auto& dto = loadData.entities[i];

        std::string newName = dto.name;
        if (i == 0) newName += " (Copy)";

        Entity* newEntity = stage.CreateEntity(newName);
        EntityID newID = newEntity->GetId();
        indexToEntityID[i] = newID;

        if (dto.transform) {
            auto* t = newEntity->GetModule<TransformModule>();
            t->SetPosition(dto.transform->position);
            t->SetRotation(dto.transform->rotation);
            t->SetScale(dto.transform->scale);
        }
        if (dto.render) {
            auto& r = newEntity->AddModule<RenderModule>();
            r.visible = dto.render->visible;
            r.castsShadows = dto.render->castsShadows;
            r.receivesShadows = dto.render->receivesShadows;
            r.materialPath = dto.render->materialPath;
            r.modelPath = dto.render->modelPath;

            if (!dto.render->modelPath.empty()) {
                assetManager.loadAsset(dto.render->modelPath);
            }
        }
        if (dto.light) {
            auto& l = newEntity->AddModule<LightModule>();
            l.type = static_cast<LightType>(dto.light->type);
            l.color = dto.light->color;
            l.intensity = dto.light->intensity;
            l.enabled = dto.light->enabled;
            l.castShadows = dto.light->castShadows;
            l.radius = dto.light->radius;
            l.cutOff = dto.light->cutOff;
            l.outerCutOff = dto.light->outerCutOff;
        }
        if (dto.rigidBody) {
            auto& rb = newEntity->AddModule<RigidBodyModule>();
            rb.motionType = static_cast<MotionType>(dto.rigidBody->motionType);
            rb.mass = dto.rigidBody->mass;
            rb.friction = dto.rigidBody->friction;
            rb.restitution = dto.rigidBody->restitution;
            rb.useCCD = dto.rigidBody->useCCD;
            rb.freezeRotX = dto.rigidBody->freezeRotX;
            rb.freezeRotY = dto.rigidBody->freezeRotY;
            rb.freezeRotZ = dto.rigidBody->freezeRotZ;
        }
        if (dto.boxCollider) {
            auto& bc = newEntity->AddModule<BoxColliderModule>();
            bc.halfExtents = dto.boxCollider->halfExtents;
            bc.offset = dto.boxCollider->offset;
            bc.isSensor = dto.boxCollider->isSensor;
        }
        if (dto.sphereCollider) {
            auto& sc = newEntity->AddModule<SphereColliderModule>();
            sc.radius = dto.sphereCollider->radius;
            sc.offset = dto.sphereCollider->offset;
            sc.isSensor = dto.sphereCollider->isSensor;
        }
        if (dto.capsuleCollider) {
            auto& cc = newEntity->AddModule<CapsuleColliderModule>();
            cc.radius = dto.capsuleCollider->radius;
            cc.halfHeight = dto.capsuleCollider->halfHeight;
            cc.offset = dto.capsuleCollider->offset;
            cc.isHorizontal = dto.capsuleCollider->isHorizontal;
            cc.isSensor = dto.capsuleCollider->isSensor;
        }
        if (dto.meshCollider) {
            auto& mc = newEntity->AddModule<MeshColliderModule>();
            mc.isSensor = dto.meshCollider->isSensor;
        }
        if (dto.camera) {
            auto& cam = newEntity->AddModule<CameraModule>();
            cam.fov = dto.camera->fov;
            cam.nearPlane = dto.camera->nearPlane;
            cam.farPlane = dto.camera->farPlane;
            cam.isPrimary = dto.camera->isPrimary;
        }
        if (dto.audioReceiver) newEntity->AddModule<AudioReceiverModule>().isActive = dto.audioReceiver->isActive;
        if (dto.audioSource) {
            auto& as = newEntity->AddModule<AudioSourceModule>();
            as.audioFilePath = dto.audioSource->audioFilePath;
            as.volume = dto.audioSource->volume;
            as.pitch = dto.audioSource->pitch;
            as.loop = dto.audioSource->loop;
            as.playOnAwake = dto.audioSource->playOnAwake;
            as.isSpatial = dto.audioSource->isSpatial;
            as.minDistance = dto.audioSource->minDistance;
            as.maxDistance = dto.audioSource->maxDistance;
        }

        if (dto.script) {
            auto& sm = newEntity->AddModule<ScriptModule>();
            sm.scriptPath = dto.script->filePath;
        }

        if (i == 0 || std::none_of(loadData.parentChildRelations.begin(), loadData.parentChildRelations.end(),
            [i](const std::pair<size_t, size_t>& rel) { return rel.second == i; })) {
            newSelectedEntities.push_back(newID);
        }
    }

    for (const auto& relation : loadData.parentChildRelations) {
        EntityID parentID = indexToEntityID[relation.first];
        EntityID childID = indexToEntityID[relation.second];
        stage.SetParent(childID, parentID);
    }

    if (m_isCut) {
        for (EntityID id : m_originalEntityIDs) stage.DeleteEntity(id);
        ClearCutData();
    }

    return newSelectedEntities;
}

void ClipboardManager::ClearCutData() {
    m_isCut = false;
    m_originalEntityIDs.clear();
    m_clipboardJSON.clear();
}