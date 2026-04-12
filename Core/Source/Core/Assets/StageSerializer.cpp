#include "AssetManager.h"
#include "StageSerializer.h"

#include "../ECS/Stage.h"
#include "../ECS/Entity.h"
#include "../ECS/TransformModule.h"
#include "../ECS/RenderModule.h"
#include "../ECS/LightModule.h"
#include "../ECS/RigidBodyModule.h"
#include "../ECS/ColliderModule.h"
#include "../Engine/Logger.h"
#include "../Engine/TypeMeta.h"

#include <glaze/glaze.hpp>

void StageSerializer::Save(Stage& stage, const std::string& filepath) {
    StageSaveData saveData;

    // Loop through EVERY entity in the stage
    for (const auto& [id, entity] : stage.GetEntities()) {
        if (!entity) continue;

        EntityDTO dto;
        dto.name = entity->GetName();

        if (auto* t = entity->GetModule<TransformModule>()) {
            dto.transform = TransformDTO{ t->GetPosition(), t->GetRotation(), t->GetScale(), t->Parent };
        }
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
        if (auto* l = entity->GetModule<LightModule>()) {
            dto.light = LightDTO{ static_cast<int>(l->type), l->color, l->intensity, l->enabled, l->castShadows, l->radius, l->cutOff, l->outerCutOff };
        }
        if (auto* rb = entity->GetModule<RigidBodyModule>()) {
            dto.rigidBody = RigidBodyDTO{ static_cast<int>(rb->motionType), rb->mass, rb->friction, rb->restitution, rb->useCCD };
        }
        if (auto* bc = entity->GetModule<BoxColliderModule>()) {
            dto.boxCollider = BoxColliderDTO{ bc->halfExtents, bc->offset };
        }
        if (auto* sc = entity->GetModule<SphereColliderModule>()) {
            dto.sphereCollider = SphereColliderDTO{ sc->radius, sc->offset };
        }
        if (auto* cc = entity->GetModule<CapsuleColliderModule>()) {
            dto.capsuleCollider = CapsuleColliderDTO{ cc->radius, cc->halfHeight, cc->offset, cc->isHorizontal };
        }

        saveData.entities.push_back(dto);
    }

    std::string buffer;
    auto err = glz::write_file_json(saveData, filepath, buffer);
    if (err) {
        MANGO_CORE_ERROR << "Failed to save Stage to: " << filepath;
    }
    else {
        MANGO_CORE_INFO << "Successfully saved Stage to: " << filepath;
    }
}

void StageSerializer::Load(Stage& stage, AssetManager& assetManager, const std::string& filepath, EntityID& pendingModelTracker) {
    StageSaveData loadData;

    std::string buffer;
    auto err = glz::read_file_json(loadData, filepath, buffer);
    if (err) {
        MANGO_CORE_ERROR << "Failed to load Stage from: " << filepath;
        return;
    }

    // Optional: Clear existing stage here before loading new entities!
    // For now, it just spawns them into the current scene.

    std::vector<Entity*> createdEntities;

    // 1. Recreate entities
    for (const auto& dto : loadData.entities) {
        Entity* entity = stage.CreateEntity(dto.name);
        createdEntities.push_back(entity);

        if (dto.transform) {
            auto* t = entity->GetModule<TransformModule>(); // Already added by CreateEntity
            t->SetPosition(dto.transform->position);
            t->SetRotation(dto.transform->rotation);
            t->SetScale(dto.transform->scale);
            // Note: Hierarchy parenting would be applied in a second pass if IDs were preserved!
        }
        if (dto.render) {
            auto& r = entity->AddModule<RenderModule>();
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
    }

    MANGO_CORE_INFO << "Successfully loaded Stage: " << filepath;
}