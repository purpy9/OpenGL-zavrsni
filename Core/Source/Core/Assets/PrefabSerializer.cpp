#include "AssetManager.h"
#include "PrefabSerializer.h"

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

#include <glaze/glaze.hpp>

void PrefabSerializer::Save(Entity* rootEntity, const std::string& filepath) {
    if (!rootEntity) return;

    EntityDTO dto;
    dto.name = rootEntity->GetName();

    if (auto* t = rootEntity->GetModule<TransformModule>()) dto.transform = TransformDTO{ t->GetPosition(), t->GetRotation(), t->GetScale(), INVALID_ENTITY_ID };
    if (auto* r = rootEntity->GetModule<RenderModule>()) {
        dto.render = RenderDTO();
        dto.render->modelPath = r->modelPath;
        dto.render->materialPath = r->materialPath;
        dto.render->visible = r->visible;
        dto.render->castsShadows = r->castsShadows;
        dto.render->receivesShadows = r->receivesShadows;
    }
    if (auto* l = rootEntity->GetModule<LightModule>()) dto.light = LightDTO{ static_cast<int>(l->type), l->color, l->intensity, l->enabled, l->castShadows, l->radius, l->cutOff, l->outerCutOff };
    if (auto* rb = rootEntity->GetModule<RigidBodyModule>()) dto.rigidBody = RigidBodyDTO{ static_cast<int>(rb->motionType), rb->mass, rb->friction, rb->restitution, rb->useCCD, rb->freezeRotX, rb->freezeRotY, rb->freezeRotZ };
    if (auto* bc = rootEntity->GetModule<BoxColliderModule>()) dto.boxCollider = BoxColliderDTO{ bc->halfExtents, bc->offset, bc->isSensor };
    if (auto* sc = rootEntity->GetModule<SphereColliderModule>()) dto.sphereCollider = SphereColliderDTO{ sc->radius, sc->offset, sc->isSensor };
    if (auto* cc = rootEntity->GetModule<CapsuleColliderModule>()) dto.capsuleCollider = CapsuleColliderDTO{ cc->radius, cc->halfHeight, cc->offset, cc->isHorizontal, cc->isSensor };
    if (auto* mc = rootEntity->GetModule<MeshColliderModule>()) dto.meshCollider = MeshColliderDTO{ mc->isSensor };
    if (auto* cam = rootEntity->GetModule<CameraModule>()) dto.camera = CameraDTO{ cam->fov, cam->nearPlane, cam->farPlane, cam->isPrimary };
    if (auto* ar = rootEntity->GetModule<AudioReceiverModule>()) dto.audioReceiver = AudioReceiverDTO{ ar->isActive };
    if (auto* as = rootEntity->GetModule<AudioSourceModule>()) dto.audioSource = AudioSourceDTO{ as->audioFilePath, as->volume, as->pitch, as->loop, as->playOnAwake, as->isSpatial, as->minDistance, as->maxDistance };
    if (auto* sm = rootEntity->GetModule<ScriptModule>()) dto.script = ScriptDTO{ sm->scriptPath };

    std::string buffer;
    auto err = glz::write_file_json(dto, filepath, buffer);
    if (err) MANGO_CORE_ERROR << "Failed to save prefab to: " << filepath;
    else MANGO_CORE_INFO << "Successfully saved prefab to: " << filepath;
}

EntityID PrefabSerializer::Load(Stage& stage, AssetManager& assetManager, const std::string& filepath, EntityID& pendingModelTracker) {
    EntityDTO dto;
    std::string buffer;
    auto err = glz::read_file_json(dto, filepath, buffer);
    if (err) {
        MANGO_CORE_ERROR << "Failed to load prefab from: " << filepath;
        return INVALID_ENTITY_ID;
    }

    Entity* entity = stage.CreateEntity(dto.name);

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
        r.materialPath = dto.render->materialPath;
        r.modelPath = dto.render->modelPath;
        if (!dto.render->modelPath.empty()) assetManager.loadAsset(dto.render->modelPath);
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
        rb.freezeRotX = dto.rigidBody->freezeRotX;
        rb.freezeRotY = dto.rigidBody->freezeRotY;
        rb.freezeRotZ = dto.rigidBody->freezeRotZ;
    }
    if (dto.boxCollider) {
        auto& bc = entity->AddModule<BoxColliderModule>();
        bc.halfExtents = dto.boxCollider->halfExtents;
        bc.offset = dto.boxCollider->offset;
        bc.isSensor = dto.boxCollider->isSensor;
    }
    if (dto.sphereCollider) {
        auto& sc = entity->AddModule<SphereColliderModule>();
        sc.radius = dto.sphereCollider->radius;
        sc.offset = dto.sphereCollider->offset;
        sc.isSensor = dto.sphereCollider->isSensor;
    }
    if (dto.capsuleCollider) {
        auto& cc = entity->AddModule<CapsuleColliderModule>();
        cc.radius = dto.capsuleCollider->radius;
        cc.halfHeight = dto.capsuleCollider->halfHeight;
        cc.offset = dto.capsuleCollider->offset;
        cc.isHorizontal = dto.capsuleCollider->isHorizontal;
        cc.isSensor = dto.capsuleCollider->isSensor;
    }
    if (dto.meshCollider) {
        auto& mc = entity->AddModule<MeshColliderModule>();
        mc.isSensor = dto.meshCollider->isSensor;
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
    if (dto.script) {
        auto& sm = entity->AddModule<ScriptModule>();
        sm.scriptPath = dto.script->filePath;
    }

    MANGO_CORE_INFO << "Successfully loaded prefab: " << filepath;
    return entity->GetId();
}