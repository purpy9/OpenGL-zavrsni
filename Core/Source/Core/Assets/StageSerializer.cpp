#include "AssetManager.h"
#include "StageSerializer.h"

#include "../ECS/Stage.h"
#include "../ECS/Entity.h"
#include "../ECS/TransformModule.h"
#include "../ECS/RenderModule.h"
#include "../ECS/LightModule.h"
#include "../ECS/RigidBodyModule.h"
#include "../ECS/ColliderModule.h"
#include "../ECS/ScriptModule.h"
#include "../ECS/CameraModule.h"
#include "../ECS/AudioModules.h"
#include "../Engine/Logger.h"
#include "../Engine/TypeMeta.h"

#include <glaze/glaze.hpp>

void StageSerializer::Save(Stage& stage, const std::string& filepath) {
    StageSaveData saveData;

    for (const auto& [id, entity] : stage.GetEntities()) {
        if (!entity) continue;

        EntityDTO dto;
        dto.name = entity->GetName();

        if (auto* t = entity->GetModule<TransformModule>()) dto.transform = TransformDTO{ t->GetPosition(), t->GetRotation(), t->GetScale(), t->Parent };
        if (auto* r = entity->GetModule<RenderModule>()) {
            dto.render = RenderDTO();
            dto.render->modelPath = r->modelPath;
            dto.render->materialPath = r->materialPath;
            dto.render->visible = r->visible;
            dto.render->castsShadows = r->castsShadows;
            dto.render->receivesShadows = r->receivesShadows;
        }
        if (auto* l = entity->GetModule<LightModule>()) dto.light = LightDTO{ static_cast<int>(l->type), l->color, l->intensity, l->enabled, l->castShadows, l->radius, l->cutOff, l->outerCutOff };
        if (auto* cam = entity->GetModule<CameraModule>()) dto.camera = CameraDTO{ cam->fov, cam->nearPlane, cam->farPlane, cam->isPrimary };
        if (auto* rb = entity->GetModule<RigidBodyModule>()) dto.rigidBody = RigidBodyDTO{ static_cast<int>(rb->motionType), rb->mass, rb->friction, rb->restitution, rb->useCCD, rb->freezeRotX, rb->freezeRotY, rb->freezeRotZ };
        if (auto* bc = entity->GetModule<BoxColliderModule>()) dto.boxCollider = BoxColliderDTO{ bc->halfExtents, bc->offset, bc->isSensor };
        if (auto* sc = entity->GetModule<SphereColliderModule>()) dto.sphereCollider = SphereColliderDTO{ sc->radius, sc->offset, sc->isSensor };
        if (auto* cc = entity->GetModule<CapsuleColliderModule>()) dto.capsuleCollider = CapsuleColliderDTO{ cc->radius, cc->halfHeight, cc->offset, cc->isHorizontal, cc->isSensor };
        if (auto* mc = entity->GetModule<MeshColliderModule>()) dto.meshCollider = MeshColliderDTO{ mc->isSensor };
        if (auto* ar = entity->GetModule<AudioReceiverModule>()) dto.audioReceiver = AudioReceiverDTO{ ar->isActive };
        if (auto* as = entity->GetModule<AudioSourceModule>()) dto.audioSource = AudioSourceDTO{ as->audioFilePath, as->volume, as->pitch, as->loop, as->playOnAwake, as->isSpatial, as->minDistance, as->maxDistance };
        if (auto* sm = entity->GetModule<ScriptModule>()) dto.script = ScriptDTO{ sm->scriptPath };

        saveData.entities.push_back(dto);
    }

    std::string buffer;
    auto err = glz::write_file_json(saveData, filepath, buffer);
    if (err) MANGO_CORE_ERROR << "Failed to save Stage to: " << filepath;
    else MANGO_CORE_INFO << "Successfully saved Stage to: " << filepath;
}

void StageSerializer::Load(Stage& stage, AssetManager& assetManager, const std::string& filepath, EntityID& pendingModelTracker) {
    StageSaveData loadData;

    std::string buffer;
    auto err = glz::read_file_json(loadData, filepath, buffer);
    if (err) {
        MANGO_CORE_ERROR << "Failed to load Stage from: " << filepath;
        return;
    }

    for (const auto& dto : loadData.entities) {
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
    }
    MANGO_CORE_INFO << "Successfully loaded Stage: " << filepath;
}