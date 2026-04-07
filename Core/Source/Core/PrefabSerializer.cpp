#include "PrefabSerializer.h"
#include "Stage.h"
#include "Entity.h"
#include "TransformModule.h"
#include "RenderModule.h"
#include "RigidBodyModule.h"
#include "LightModule.h"
#include "ColliderModule.h"
#include "AssetManager.h"
#include "Material.h"
#include "Shader.h"
#include <fstream>
#include <sstream>
#include <iostream>

// Include the Glaze Library
#include <glaze/glaze.hpp>

// ==========================================
// 1. TEACH GLAZE TO UNDERSTAND GLM MATH
// ==========================================
template <>
struct glz::meta<glm::vec3> {
    using T = glm::vec3;
    static constexpr auto value = array(&T::x, &T::y, &T::z);
};

template <>
struct glz::meta<glm::quat> {
    using T = glm::quat;
    static constexpr auto value = array(&T::x, &T::y, &T::z, &T::w);
};


// ==========================================
// 2. TEACH GLAZE WHICH COMPONENTS TO SAVE
// ==========================================
template <>
struct glz::meta<BoxColliderModule> {
    using T = BoxColliderModule;
    static constexpr auto value = object("HalfExtents", &T::halfExtents, "Offset", &T::offset);
};

template <>
struct glz::meta<SphereColliderModule> {
    using T = SphereColliderModule;
    static constexpr auto value = object("Radius", &T::radius, "Offset", &T::offset);
};

template <>
struct glz::meta<CapsuleColliderModule> {
    using T = CapsuleColliderModule;
    static constexpr auto value = object("Radius", &T::radius, "HalfHeight", &T::halfHeight, "Offset", &T::offset);
};


// ==========================================
// 3. THE PREFAB DATA TRANSFER OBJECT (DTO)
// ==========================================
// std::optional ensures that if a module doesn't exist, Glaze cleanly skips it in the JSON!
struct PrefabDTO {
    std::string Name;

    struct TransformDTO {
        glm::vec3 Position{ 0.0f };
        glm::quat Rotation{ 1.0f, 0.0f, 0.0f, 0.0f };
        glm::vec3 Scale{ 1.0f };
    };
    std::optional<TransformDTO> Transform;

    struct RenderDTO {
        std::string ModelPath;
    };
    std::optional<RenderDTO> Render;

    struct RigidBodyDTO {
        int MotionType;
        float Mass;
        float Friction;
        float Restitution;
    };
    std::optional<RigidBodyDTO> RigidBody;

    std::optional<BoxColliderModule> BoxCollider;
    std::optional<SphereColliderModule> SphereCollider;
    std::optional<CapsuleColliderModule> CapsuleCollider;

    struct LightDTO {
        int Type;
        bool Enabled;
        glm::vec3 Color;
        float Intensity;
        bool CastShadows;
        float Radius;
        float Constant;
        float Linear;
        float Quadratic;
        float CutOff;
        float OuterCutOff;
    };
    std::optional<LightDTO> Light; // <--- This tells Glaze to save it!
};


// ==========================================
// 4. SERIALIZATION LOGIC
// ==========================================

void PrefabSerializer::Save(Entity* entity, const std::string& filepath) {
    PrefabDTO dto;
    dto.Name = entity->GetName();

    if (auto* t = entity->GetModule<TransformModule>()) {
        dto.Transform = PrefabDTO::TransformDTO{ t->GetPosition(), t->GetRotation(), t->GetScale() };
    }
    if (auto* r = entity->GetModule<RenderModule>()) {
        dto.Render = PrefabDTO::RenderDTO{ r->model ? r->model->GetPath() : "NONE" };
    }
    if (auto* rb = entity->GetModule<RigidBodyModule>()) {
        dto.RigidBody = PrefabDTO::RigidBodyDTO{ static_cast<int>(rb->motionType), rb->mass, rb->friction, rb->restitution };
    }

    if (auto* bc = entity->GetModule<BoxColliderModule>()) dto.BoxCollider = *bc;
    else if (auto* sc = entity->GetModule<SphereColliderModule>()) dto.SphereCollider = *sc;
    else if (auto* cc = entity->GetModule<CapsuleColliderModule>()) dto.CapsuleCollider = *cc;

    if (auto* l = entity->GetModule<LightModule>()) {
        dto.Light = PrefabDTO::LightDTO{
            static_cast<int>(l->type),
            l->enabled,
            l->color,
            l->intensity,
            l->castShadows,
            l->radius,
            l->constant,
            l->linear,
            l->quadratic,
            l->cutOff,
            l->outerCutOff
        };
    }

    // Convert the entire DTO struct to a formatted JSON string
    std::string jsonString;
    glz::write < glz::opts{ .prettify = true } > (dto, jsonString);

    std::ofstream file(filepath);
    if (file.is_open()) {
        file << jsonString;
        file.close();
        std::cout << "Saved JSON Prefab: " << filepath << std::endl;
    }
}

EntityID PrefabSerializer::Load(Stage& stage, AssetManager& assetManager, std::shared_ptr<Shader> mainShader,
    const std::string& filepath, EntityID& pendingModelTracker) {

    std::ifstream file(filepath);
    if (!file.is_open()) return INVALID_ENTITY_ID;

    std::stringstream ss;
    ss << file.rdbuf();
    std::string jsonString = ss.str();

    // Parse the JSON string directly into our DTO struct!
    PrefabDTO dto;
    auto parseError = glz::read_json(dto, jsonString);
    if (parseError) {
        std::cerr << "Glaze Failed to parse JSON prefab: " << filepath << std::endl;
        return INVALID_ENTITY_ID;
    }

    // Reconstruct the Entity
    EntityID newId = stage.CreateEntity()->GetId();
    Entity* entity = stage.GetEntity(newId);

    entity->SetName(dto.Name);

    if (dto.Transform) {
        auto* t = entity->GetModule<TransformModule>();
        t->SetPosition(dto.Transform->Position);
        t->SetRotation(dto.Transform->Rotation);
        t->SetScale(dto.Transform->Scale);
    }

    if (dto.Render) {
        if (dto.Render->ModelPath != "NONE") {
            auto& r = entity->AddModule<RenderModule>();
            r.material = std::make_shared<Material>();
            r.material->shader = mainShader;

            pendingModelTracker = newId;
            assetManager.loadAssetAsync(dto.Render->ModelPath);
        }
    }

    if (dto.RigidBody) {
        auto& rb = entity->AddModule<RigidBodyModule>();
        rb.motionType = static_cast<MotionType>(dto.RigidBody->MotionType);
        rb.mass = dto.RigidBody->Mass;
        rb.friction = dto.RigidBody->Friction;
        rb.restitution = dto.RigidBody->Restitution;
    }

    if (dto.BoxCollider) {
        auto& bc = entity->AddModule<BoxColliderModule>();
        bc.halfExtents = dto.BoxCollider->halfExtents;
        bc.offset = dto.BoxCollider->offset;
    }
    else if (dto.SphereCollider) {
        auto& sc = entity->AddModule<SphereColliderModule>();
        sc.radius = dto.SphereCollider->radius;
        sc.offset = dto.SphereCollider->offset;
    }
    else if (dto.CapsuleCollider) {
        auto& cc = entity->AddModule<CapsuleColliderModule>();
        cc.radius = dto.CapsuleCollider->radius;
        cc.halfHeight = dto.CapsuleCollider->halfHeight;
        cc.offset = dto.CapsuleCollider->offset;
    }

    if (dto.Light) {
        auto& l = entity->AddModule<LightModule>();
        l.type = static_cast<LightType>(dto.Light->Type);
        l.enabled = dto.Light->Enabled;
        l.color = dto.Light->Color;
        l.intensity = dto.Light->Intensity;
        l.castShadows = dto.Light->CastShadows;
        l.radius = dto.Light->Radius;
        l.constant = dto.Light->Constant;
        l.linear = dto.Light->Linear;
        l.quadratic = dto.Light->Quadratic;
        l.cutOff = dto.Light->CutOff;
        l.outerCutOff = dto.Light->OuterCutOff;
    }

    return newId;
}