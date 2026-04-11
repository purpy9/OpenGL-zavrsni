#include "ClipboardManager.h"
#include "Stage.h"
#include "Entity.h"
#include "TransformModule.h"
#include "RenderModule.h"
#include "LightModule.h"
#include "RigidBodyModule.h"
#include "ColliderModule.h"
#include "CameraModule.h"
#include "AudioModules.h"
#include "Material.h"
#include "Model.h"
#include "Shader.h"
#include "TypeMeta.h" // Mandatory for GLM types to serialize
#include <glaze/glaze.hpp>
#include <unordered_set>
#include <iostream>

// ==========================================
// INTERNAL DTOs FOR COMPLEX MODULES
// ==========================================
struct TransformDTO {
    glm::vec3 position;
    glm::quat rotation;
    glm::vec3 scale;
};

struct RenderDTO {
    std::string modelPath;
    bool visible = true;
    bool castsShadows = true;
    bool receivesShadows = true;
    MaterialData material;
};

struct RigidBodyDTO {
    int motionType;
    float mass;
    float friction;
    float restitution;
};

struct AudioSourceDTO {
    std::string audioFilePath;
    float volume;
    float pitch;
    bool loop;
    bool playOnAwake;
    bool isSpatial;
    float minDistance;
    float maxDistance;
};

struct LightDTO {
    int type;
    glm::vec3 color;
    float intensity;
    bool enabled;
    bool castShadows;
    float constant;
    float linear;
    float quadratic;
    float radius;
    float cutOff;
    float outerCutOff;
};

struct BoxColliderDTO { glm::vec3 halfExtents; glm::vec3 offset; };
struct SphereColliderDTO { float radius; glm::vec3 offset; };
struct CapsuleColliderDTO { float radius; float halfHeight; glm::vec3 offset; bool isHorizontal; };
struct CameraDTO { float fov; float nearPlane; float farPlane; bool isPrimary; };
struct AudioReceiverDTO { bool isActive; };

// The core snapshot. If a module isn't attached, std::optional ensures it is skipped in the JSON!
struct ClipboardEntitySnapshot {
    std::string name;
    std::optional<TransformDTO> transform;
    std::optional<RenderDTO> render;
    std::optional<RigidBodyDTO> rigidBody;
    std::optional<LightDTO> light;                 // Updated
    std::optional<BoxColliderDTO> boxCollider;     // Updated
    std::optional<SphereColliderDTO> sphereCollider; // Updated
    std::optional<CapsuleColliderDTO> capsuleCollider; // Updated
    std::optional<CameraDTO> camera;               // Updated
    std::optional<AudioSourceDTO> audioSource;
    std::optional<AudioReceiverDTO> audioReceiver; // Updated
};

struct ClipboardSaveData {
    std::vector<ClipboardEntitySnapshot> entities;
    std::vector<std::pair<size_t, size_t>> parentChildRelations; // [ParentIndex, ChildIndex]
};


// ==========================================
// CLIPBOARD IMPLEMENTATION
// ==========================================

void ClipboardManager::CaptureHierarchy(Stage& stage, const std::vector<EntityID>& selectedEntities) {
    if (selectedEntities.empty()) return;

    std::unordered_set<EntityID> selectedSet(selectedEntities.begin(), selectedEntities.end());
    std::unordered_map<EntityID, size_t> entityToIndex;

    ClipboardSaveData saveData;
    m_originalEntityIDs.clear();

    // 1. Snapshot every selected entity
    for (EntityID id : selectedEntities) {
        Entity* entity = stage.GetEntity(id);
        if (!entity) continue;

        size_t index = saveData.entities.size();
        entityToIndex[id] = index;
        m_originalEntityIDs.push_back(id);

        ClipboardEntitySnapshot snapshot;
        snapshot.name = entity->GetName();

        if (auto* t = entity->GetModule<TransformModule>()) {
            snapshot.transform = TransformDTO{ t->GetPosition(), t->GetRotation(), t->GetScale() };
        }
        if (auto* r = entity->GetModule<RenderModule>()) {
            RenderDTO rd;
            rd.visible = r->visible;
            rd.castsShadows = r->castsShadows;
            rd.receivesShadows = r->receivesShadows;
            if (r->model) rd.modelPath = r->model->GetPath();
            if (r->material) rd.material = r->material->data;
            snapshot.render = rd;
        }
        if (auto* rb = entity->GetModule<RigidBodyModule>()) {
            snapshot.rigidBody = RigidBodyDTO{ static_cast<int>(rb->motionType), rb->mass, rb->friction, rb->restitution };
        }
        if (auto* l = entity->GetModule<LightModule>()) {
            snapshot.light = LightDTO{ static_cast<int>(l->type), l->color, l->intensity, l->enabled, l->castShadows, l->constant, l->linear, l->quadratic, l->radius, l->cutOff, l->outerCutOff };
        }
        if (auto* bc = entity->GetModule<BoxColliderModule>()) snapshot.boxCollider = BoxColliderDTO{ bc->halfExtents, bc->offset };
        if (auto* sc = entity->GetModule<SphereColliderModule>()) snapshot.sphereCollider = SphereColliderDTO{ sc->radius, sc->offset };
        if (auto* cc = entity->GetModule<CapsuleColliderModule>()) snapshot.capsuleCollider = CapsuleColliderDTO{ cc->radius, cc->halfHeight, cc->offset, cc->isHorizontal };
        if (auto* cam = entity->GetModule<CameraModule>()) snapshot.camera = CameraDTO{ cam->fov, cam->nearPlane, cam->farPlane, cam->isPrimary };

        if (auto* as = entity->GetModule<AudioSourceModule>()) {
            snapshot.audioSource = AudioSourceDTO{ as->audioFilePath, as->volume, as->pitch, as->loop,
                                                   as->playOnAwake, as->isSpatial, as->minDistance, as->maxDistance };
        }
        if (auto* ar = entity->GetModule<AudioReceiverModule>()) snapshot.audioReceiver = AudioReceiverDTO{ ar->isActive };

        saveData.entities.push_back(snapshot);
    }

    // 2. Map Hierarchy relative to the copied chunk
    for (size_t i = 0; i < selectedEntities.size(); ++i) {
        Entity* entity = stage.GetEntity(selectedEntities[i]);
        if (!entity) continue;

        auto* transform = entity->GetModule<TransformModule>();
        if (!transform) continue;

        for (EntityID childId : transform->Children) {
            if (selectedSet.count(childId)) {
                saveData.parentChildRelations.push_back({ i, entityToIndex[childId] });
            }
        }
    }

    // 3. Serialize to JSON
    glz::write_json(saveData, m_clipboardJSON);
}

void ClipboardManager::Copy(Stage& stage, const std::vector<EntityID>& selectedEntities) {
    CaptureHierarchy(stage, selectedEntities);
    m_isCut = false;
}

void ClipboardManager::Cut(Stage& stage, std::vector<EntityID>& selectedEntities) {
    CaptureHierarchy(stage, selectedEntities);
    m_isCut = true;
}

void ClipboardManager::ClearCutData() {
    m_clipboardJSON.clear();
    m_originalEntityIDs.clear();
    m_isCut = false;
}

std::vector<EntityID> ClipboardManager::Paste(Stage& stage,
    std::unordered_map<std::string, std::shared_ptr<Model>>& modelCache,
    std::shared_ptr<Shader> mainShader)
{
    if (!HasData()) return {};

    ClipboardSaveData saveData;
    if (glz::read_json(saveData, m_clipboardJSON)) {
        std::cerr << "ClipboardManager Error: Failed to deserialize Glaze JSON." << std::endl;
        return {};
    }

    std::vector<EntityID> newEntityIDs;
    std::unordered_map<size_t, EntityID> indexToEntityID;

    // Figure out which pasted entities are "Roots" so we only offset them, preserving hierarchy shape
    std::unordered_set<size_t> childIndices;
    for (const auto& relation : saveData.parentChildRelations) {
        childIndices.insert(relation.second);
    }

    // 1. Recreate Entities
    for (size_t i = 0; i < saveData.entities.size(); ++i) {
        const auto& snap = saveData.entities[i];
        Entity* newEntity = stage.CreateEntity(snap.name + (m_isCut ? "" : " Copy"));
        EntityID id = newEntity->GetId();

        newEntityIDs.push_back(id);
        indexToEntityID[i] = id;

        if (snap.transform) {
            auto* t = newEntity->GetModule<TransformModule>();
            glm::vec3 finalPos = snap.transform->position;

            // Only apply the offset if it's a copy AND this entity is a root
            if (!m_isCut && childIndices.find(i) == childIndices.end()) {
                finalPos += glm::vec3(0.5f);
            }

            t->SetPosition(finalPos);
            t->SetRotation(snap.transform->rotation);
            t->SetScale(snap.transform->scale);
        }

        if (snap.render) {
            auto& r = newEntity->AddModule<RenderModule>();
            r.visible = snap.render->visible;
            r.castsShadows = snap.render->castsShadows;
            r.receivesShadows = snap.render->receivesShadows;

            r.material = std::make_shared<Material>(snap.render->material);
            r.material->shader = mainShader;

            if (!snap.render->modelPath.empty() && modelCache.count(snap.render->modelPath)) {
                r.model = modelCache[snap.render->modelPath];
            }
        }

        if (snap.rigidBody) {
            auto& rb = newEntity->AddModule<RigidBodyModule>();
            rb.motionType = static_cast<MotionType>(snap.rigidBody->motionType);
            rb.mass = snap.rigidBody->mass;
            rb.friction = snap.rigidBody->friction;
            rb.restitution = snap.rigidBody->restitution;
        }

        if (snap.light) {
            auto& l = newEntity->AddModule<LightModule>();
            l.type = static_cast<LightType>(snap.light->type);
            l.color = snap.light->color;
            l.intensity = snap.light->intensity;
            l.enabled = snap.light->enabled;
            l.castShadows = snap.light->castShadows;
            l.constant = snap.light->constant;
            l.linear = snap.light->linear;
            l.quadratic = snap.light->quadratic;
            l.radius = snap.light->radius;
            l.cutOff = snap.light->cutOff;
            l.outerCutOff = snap.light->outerCutOff;
        }

        if (snap.boxCollider) {
            auto& bc = newEntity->AddModule<BoxColliderModule>();
            bc.halfExtents = snap.boxCollider->halfExtents;
            bc.offset = snap.boxCollider->offset;
        }
        if (snap.sphereCollider) {
            auto& sc = newEntity->AddModule<SphereColliderModule>();
            sc.radius = snap.sphereCollider->radius;
            sc.offset = snap.sphereCollider->offset;
        }
        if (snap.capsuleCollider) {
            auto& cc = newEntity->AddModule<CapsuleColliderModule>();
            cc.radius = snap.capsuleCollider->radius;
            cc.halfHeight = snap.capsuleCollider->halfHeight;
            cc.offset = snap.capsuleCollider->offset;
            cc.isHorizontal = snap.capsuleCollider->isHorizontal;
        }
        if (snap.camera) {
            auto& cam = newEntity->AddModule<CameraModule>();
            cam.fov = snap.camera->fov;
            cam.nearPlane = snap.camera->nearPlane;
            cam.farPlane = snap.camera->farPlane;
            cam.isPrimary = snap.camera->isPrimary;
        }
        if (snap.audioReceiver) {
            newEntity->AddModule<AudioReceiverModule>().isActive = snap.audioReceiver->isActive;
        }
    }

    // 2. Re-establish Hierarchy
    for (const auto& relation : saveData.parentChildRelations) {
        EntityID parentID = indexToEntityID[relation.first];
        EntityID childID = indexToEntityID[relation.second];
        stage.SetParent(childID, parentID);
    }

    // 3. Cleanup original entities if it was a Cut
    if (m_isCut) {
        for (EntityID id : m_originalEntityIDs) {
            stage.DeleteEntity(id);
        }
        ClearCutData(); // A cut can only be pasted once by default design
    }

    return newEntityIDs;
}