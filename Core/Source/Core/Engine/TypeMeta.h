#ifndef TYPEMETA_H
#define TYPEMETA_H

#include "../Graphics/Material.h"

#include <glaze/glaze.hpp>
#include <glm.hpp>
#include <gtc/quaternion.hpp>
#include <string>
#include <optional>
#include <vector>
#include <compare>

template <> struct glz::meta<glm::vec2> {
    using T = glm::vec2;
    static constexpr auto value = array(&T::x, &T::y);
};
template <> struct glz::meta<glm::vec3> {
    using T = glm::vec3;
    static constexpr auto value = array(&T::x, &T::y, &T::z);
};
template <> struct glz::meta<glm::vec4> {
    using T = glm::vec4;
    static constexpr auto value = array(&T::x, &T::y, &T::z, &T::w);
};
template <> struct glz::meta<glm::quat> {
    using T = glm::quat;
    static constexpr auto value = array(&T::w, &T::x, &T::y, &T::z);
};

// ==========================================
// UNIVERSAL COMPONENT DTOs
// ==========================================
struct TransformDTO { glm::vec3 position = glm::vec3(0.0f); glm::quat rotation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f); glm::vec3 scale = glm::vec3(1.0f); uint32_t parentID = 0; };
struct RenderDTO { std::string modelPath; std::string materialPath; bool visible = true; bool castsShadows = true; bool receivesShadows = true; };
struct LightDTO { int type = 0; glm::vec3 color = glm::vec3(1.0f); float intensity = 1.0f; bool enabled = true; bool castShadows = true; float radius = 10.0f; float cutOff = 12.5f; float outerCutOff = 15.0f; };
struct RigidBodyDTO { int motionType = 2; float mass = 1.0f; float friction = 0.2f; float restitution = 0.0f; bool useCCD = false; bool freezeRotX = false; bool freezeRotY = false; bool freezeRotZ = false; };
struct BoxColliderDTO { glm::vec3 halfExtents; glm::vec3 offset; bool isSensor = false; };
struct SphereColliderDTO { float radius; glm::vec3 offset; bool isSensor = false; };
struct CapsuleColliderDTO { float radius; float halfHeight; glm::vec3 offset; bool isHorizontal = false; bool isSensor = false; };
struct MeshColliderDTO { bool isSensor = false; };
struct CameraDTO { float fov = 45.0f; float nearPlane = 0.1f; float farPlane = 1000.0f; bool isPrimary = true; };
struct AudioReceiverDTO { bool isActive = true; };
struct AudioSourceDTO { std::string audioFilePath; float volume = 1.0f; float pitch = 1.0f; bool loop = false; bool playOnAwake = true; bool isSpatial = true; float minDistance = 1.0f; float maxDistance = 50.0f; };
struct ScriptDTO { std::string filePath; };

// ==========================================
// UNIVERSAL ENTITY DTO
// ==========================================
struct EntityDTO {
    std::string name;
    std::optional<TransformDTO> transform;
    std::optional<RenderDTO> render;
    std::optional<LightDTO> light;
    std::optional<RigidBodyDTO> rigidBody;
    std::optional<BoxColliderDTO> boxCollider;
    std::optional<SphereColliderDTO> sphereCollider;
    std::optional<CapsuleColliderDTO> capsuleCollider;
    std::optional<MeshColliderDTO> meshCollider;
    std::optional<CameraDTO> camera;
    std::optional<AudioReceiverDTO> audioReceiver;
    std::optional<AudioSourceDTO> audioSource;
    std::optional<ScriptDTO> script;
};
struct StageSaveData {
    std::vector<EntityDTO> entities;
};

// ==========================================
// GLAZE MACROS
// ==========================================
template <> struct glz::meta<TransformDTO> { using T = TransformDTO; static constexpr auto value = object("position", &T::position, "rotation", &T::rotation, "scale", &T::scale, "parentID", &T::parentID); };
template <> struct glz::meta<RenderDTO> { using T = RenderDTO; static constexpr auto value = object("modelPath", &T::modelPath, "materialPath", &T::materialPath, "visible", &T::visible, "castsShadows", &T::castsShadows, "receivesShadows", &T::receivesShadows); };
template <> struct glz::meta<LightDTO> { using T = LightDTO; static constexpr auto value = object("type", &T::type, "color", &T::color, "intensity", &T::intensity, "enabled", &T::enabled, "castShadows", &T::castShadows, "radius", &T::radius, "cutOff", &T::cutOff, "outerCutOff", &T::outerCutOff); };
template <> struct glz::meta<RigidBodyDTO> { using T = RigidBodyDTO; static constexpr auto value = object("motionType", &T::motionType, "mass", &T::mass, "friction", &T::friction, "restitution", &T::restitution, "useCCD", &T::useCCD, "freezeRotX", &T::freezeRotX, "freezeRotY", &T::freezeRotY, "freezeRotZ", &T::freezeRotZ); };
template <> struct glz::meta<BoxColliderDTO> { using T = BoxColliderDTO; static constexpr auto value = object("halfExtents", &T::halfExtents, "offset", &T::offset, "isSensor", &T::isSensor); };
template <> struct glz::meta<SphereColliderDTO> { using T = SphereColliderDTO; static constexpr auto value = object("radius", &T::radius, "offset", &T::offset, "isSensor", &T::isSensor); };
template <> struct glz::meta<CapsuleColliderDTO> { using T = CapsuleColliderDTO; static constexpr auto value = object("radius", &T::radius, "halfHeight", &T::halfHeight, "offset", &T::offset, "isHorizontal", &T::isHorizontal, "isSensor", &T::isSensor); };
template <> struct glz::meta<MeshColliderDTO> { using T = MeshColliderDTO; static constexpr auto value = object("isSensor", &T::isSensor); };
template <> struct glz::meta<CameraDTO> { using T = CameraDTO; static constexpr auto value = object("fov", &T::fov, "nearPlane", &T::nearPlane, "farPlane", &T::farPlane, "isPrimary", &T::isPrimary); };
template <> struct glz::meta<AudioReceiverDTO> { using T = AudioReceiverDTO; static constexpr auto value = object("isActive", &T::isActive); };
template <> struct glz::meta<AudioSourceDTO> { using T = AudioSourceDTO; static constexpr auto value = object("audioFilePath", &T::audioFilePath, "volume", &T::volume, "pitch", &T::pitch, "loop", &T::loop, "playOnAwake", &T::playOnAwake, "isSpatial", &T::isSpatial, "minDistance", &T::minDistance, "maxDistance", &T::maxDistance); };
template <> struct glz::meta<ScriptDTO> { using T = ScriptDTO; static constexpr auto value = object("scriptPath", &T::filePath); };

template <> struct glz::meta<EntityDTO> {
    using T = EntityDTO;
    static constexpr auto value = object(
        "name", &T::name, "transform", &T::transform, "render", &T::render, "light", &T::light,
        "rigidBody", &T::rigidBody, "boxCollider", &T::boxCollider, "sphereCollider", &T::sphereCollider,
        "capsuleCollider", &T::capsuleCollider, "meshCollider", &T::meshCollider, "camera", &T::camera,
        "audioReceiver", &T::audioReceiver, "audioSource", &T::audioSource, "script", &T::script
    );
};
template <> struct glz::meta<StageSaveData> { using T = StageSaveData; static constexpr auto value = object("entities", &T::entities); };

template <> struct glz::meta<MaterialData> {
    using T = MaterialData;
    static constexpr auto value = object(
        "name", &T::name,
        "albedoTexture", &T::albedoTexture,
        "normalTexture", &T::normalTexture,
        "metallicTexture", &T::metallicTexture,
        "roughnessTexture", &T::roughnessTexture,
        "aoTexture", &T::aoTexture,
        "emissiveTexture", &T::emissiveTexture,
        "albedoColor", &T::albedoColor,
        "emissiveColor", &T::emissiveColor,
        "metallic", &T::metallic,
        "roughness", &T::roughness,
        "ao", &T::ao,
        "emissiveStrength", &T::emissiveStrength,
        "useAlbedoTexture", &T::useAlbedoTexture,
        "useNormalTexture", &T::useNormalTexture,
        "useMetallicTexture", &T::useMetallicTexture,
        "useRoughnessTexture", &T::useRoughnessTexture,
        "useAOTexture", &T::useAOTexture,
        "useEmissiveTexture", &T::useEmissiveTexture,
        "normalStrength", &T::normalStrength,
        "alphaCutoff", &T::alphaCutoff,
        "doubleSided", &T::doubleSided,
        "uvTiling", &T::uvTiling,
        "useAlphaCutoff", &T::useAlphaCutoff
    );
};

#endif // !TYPEMETA_H