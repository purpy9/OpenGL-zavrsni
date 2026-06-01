#include "DeleteEntityCommand.h"

#include "../ECS/Stage.h"
#include "../ECS/Entity.h"
#include "../ECS/TransformModule.h"
#include "../ECS/RenderModule.h"
#include "../ECS/LightModule.h"
#include "../ECS/RigidBodyModule.h"
#include "../ECS/ColliderModule.h"
#include "../ECS/CameraModule.h"
#include "../ECS/AudioModules.h"
#include "../Assets/AssetManager.h"
#include "../Engine/TypeMeta.h"
#include "../Engine/Logger.h"

#include <glaze/glaze.hpp>
#include <algorithm> // for std::remove

DeleteEntityCommand::DeleteEntityCommand(Stage& stage, AssetManager& assetManager,
    std::vector<EntityID>& selectedEntities,EntityID& pendingModelTracker, EntityID entityID)
    : m_stage(stage), m_assetManager(assetManager), m_selectedEntities(selectedEntities),
    m_pendingModelTracker(pendingModelTracker), m_entityID(entityID) {}

void DeleteEntityCommand::Execute() {
    Entity* entity = m_stage.GetEntity(m_entityID);
    if (!entity) return;

    // 1. Capture the entity's soul into a DTO
    EntityDTO dto;
    dto.name = entity->GetName();

    if (auto* t = entity->GetModule<TransformModule>()) dto.transform = TransformDTO{ t->GetPosition(), t->GetRotation(), t->GetScale(), t->Parent };
    if (auto* r = entity->GetModule<RenderModule>()) {
        std::string path = r->model ? r->model->GetPath() : "";
        // THE FIX: Explicitly assign the DTO fields so materialPath isn't lost!
        dto.render = RenderDTO();
        dto.render->modelPath = path;
        dto.render->materialPath = r->materialPath;
        dto.render->visible = r->visible;
        dto.render->castsShadows = r->castsShadows;
        dto.render->receivesShadows = r->receivesShadows;
    }
    if (auto* l = entity->GetModule<LightModule>()) dto.light = LightDTO{ static_cast<int>(l->type), l->color, l->intensity, l->enabled, l->castShadows, l->radius, l->cutOff, l->outerCutOff };
    if (auto* rb = entity->GetModule<RigidBodyModule>()) dto.rigidBody = RigidBodyDTO{ static_cast<int>(rb->motionType), rb->mass, rb->friction, rb->restitution, rb->useCCD };
    if (auto* bc = entity->GetModule<BoxColliderModule>()) dto.boxCollider = BoxColliderDTO{ bc->halfExtents, bc->offset };
    if (auto* sc = entity->GetModule<SphereColliderModule>()) dto.sphereCollider = SphereColliderDTO{ sc->radius, sc->offset };
    if (auto* cc = entity->GetModule<CapsuleColliderModule>()) dto.capsuleCollider = CapsuleColliderDTO{ cc->radius, cc->halfHeight, cc->offset, cc->isHorizontal };
    if (auto* cam = entity->GetModule<CameraModule>()) dto.camera = CameraDTO{ cam->fov, cam->nearPlane, cam->farPlane, cam->isPrimary };
    if (auto* ar = entity->GetModule<AudioReceiverModule>()) dto.audioReceiver = AudioReceiverDTO{ ar->isActive };
    if (auto* as = entity->GetModule<AudioSourceModule>()) dto.audioSource = AudioSourceDTO{ as->audioFilePath, as->volume, as->pitch, as->loop, as->playOnAwake, as->isSpatial, as->minDistance, as->maxDistance };

    // 2. Save it to our string buffer
    auto err = glz::write_json(dto, m_serializedData);
    if (err) MANGO_CORE_ERROR << "Failed to serialize deleted entity!";

    // 3. Cure the Dangling Pointer: Remove from selection list before destruction
    m_selectedEntities.erase(std::remove(m_selectedEntities.begin(), m_selectedEntities.end(), m_entityID), m_selectedEntities.end());

    // 4. Destroy the entity
    m_stage.DeleteEntity(m_entityID);
    MANGO_CORE_TRACE << "Execute: Deleted Entity " << m_entityID;
}

void DeleteEntityCommand::Undo() {
    if (m_serializedData.empty()) return;

    // 1. Read the soul back from the JSON string
    EntityDTO dto;
    auto err = glz::read_json(dto, m_serializedData);
    if (err) {
        MANGO_CORE_ERROR << "Undo Failed: Glaze could not parse the entity JSON.";
        return;
    }

    // 2. Reincarnate the entity!
    Entity* entity = m_stage.CreateEntity(dto.name);

    // Update our m_entityID to the newly generated one
    m_entityID = entity->GetId();

    if (dto.transform) {
        auto* t = entity->GetModule<TransformModule>();
        t->SetPosition(dto.transform->position);
        t->SetRotation(dto.transform->rotation);
        t->SetScale(dto.transform->scale);
    }
    if (dto.render) {
        auto& r = entity->AddModule<RenderModule>();
        r.visible = dto.render->visible;
        r.castsShadows = dto.render->castsShadows;
        r.receivesShadows = dto.render->receivesShadows;
        r.modelPath = dto.render->modelPath;

        if (!dto.render->modelPath.empty()) {
            m_pendingModelTracker = m_entityID;
            m_assetManager.loadAssetAsync(dto.render->modelPath);
        }
    }
    if (dto.light) {
        auto& l = entity->AddModule<LightModule>();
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
        auto& rb = entity->AddModule<RigidBodyModule>();
        rb.motionType = static_cast<MotionType>(dto.rigidBody->motionType);
        rb.mass = dto.rigidBody->mass;
        rb.friction = dto.rigidBody->friction;
        rb.restitution = dto.rigidBody->restitution;
        rb.useCCD = dto.rigidBody->useCCD;
    }
    if (dto.boxCollider) {
        auto& bc = entity->AddModule<BoxColliderModule>();
        bc.halfExtents = dto.boxCollider->halfExtents;
        bc.offset = dto.boxCollider->offset;
    }
    if (dto.sphereCollider) {
        auto& sc = entity->AddModule<SphereColliderModule>();
        sc.radius = dto.sphereCollider->radius;
        sc.offset = dto.sphereCollider->offset;
    }
    if (dto.capsuleCollider) {
        auto& cc = entity->AddModule<CapsuleColliderModule>();
        cc.radius = dto.capsuleCollider->radius;
        cc.halfHeight = dto.capsuleCollider->halfHeight;
        cc.offset = dto.capsuleCollider->offset;
        cc.isHorizontal = dto.capsuleCollider->isHorizontal;
    }
    if (dto.camera) {
        auto& cam = entity->AddModule<CameraModule>();
        cam.fov = dto.camera->fov;
        cam.nearPlane = dto.camera->nearPlane;
        cam.farPlane = dto.camera->farPlane;
        cam.isPrimary = dto.camera->isPrimary;
    }
    if (dto.audioReceiver) entity->AddModule<AudioReceiverModule>().isActive = dto.audioReceiver->isActive;
    if (dto.audioSource) {
        auto& as = entity->AddModule<AudioSourceModule>();
        as.audioFilePath = dto.audioSource->audioFilePath;
        as.volume = dto.audioSource->volume;
        as.pitch = dto.audioSource->pitch;
        as.loop = dto.audioSource->loop;
        as.playOnAwake = dto.audioSource->playOnAwake;
        as.isSpatial = dto.audioSource->isSpatial;
        as.minDistance = dto.audioSource->minDistance;
        as.maxDistance = dto.audioSource->maxDistance;
    }

    MANGO_CORE_TRACE << "Undo: Recreated Entity " << m_entityID;

    m_selectedEntities.push_back(m_entityID);
}