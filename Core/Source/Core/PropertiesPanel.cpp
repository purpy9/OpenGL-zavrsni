#include "PropertiesPanel.h"
#include "Core/Stage.h"
#include "Core/Entity.h"
#include "Core/Shader.h"
#include "Core/RenderModule.h"
#include "Core/TransformModule.h"
#include "Core/LightModule.h"
#include "Core/AudioModules.h"
#include "Core/CameraModule.h"
#include "Core/Material.h"
#include "Core/MaterialLoader.h"
#include "Core/FileDialog.h"
#include "Core/AssetManager.h"
#include "imgui.h"
#include "miniaudio.h"
#include <glm.hpp>
#include <gtc/quaternion.hpp>
#include <gtc/type_ptr.hpp>
#include <cstring>
#include <filesystem>
#include <algorithm>

namespace fs = std::filesystem;

PropertiesPanel::PropertiesPanel(Stage& stage,
    std::vector<EntityID>& selectedEntities,
    std::shared_ptr<Shader> mainShader,
    AssetManager& assetManager,
    EntityID& entityPendingModelLoad)
    : m_stage(stage)
    , m_selectedEntities(selectedEntities)
    , m_mainShader(mainShader)
    , m_assetManager(assetManager)
    , m_entityPendingModelLoad(entityPendingModelLoad) {
    initializeModuleOptions();
}

void PropertiesPanel::initializeModuleOptions() {
    m_availableModules.clear();

    // 1. SINGLETONS (Hide themselves from the menu once added)
    m_availableModules.push_back({
        "RigidBody",
        [](Entity* e) { e->AddModule<RigidBodyModule>(); },
        [](Entity* e) { return e->HasModule<RigidBodyModule>(); }, // Returns true if it exists, hiding it
        [](Entity* e) {}, // Specific removal is handled in Draw() now
        true
        });

    m_availableModules.push_back({
        "Render",
        [](Entity* e) { e->AddModule<RenderModule>(); },
        [](Entity* e) { return e->HasModule<RenderModule>(); },
        [](Entity* e) {},
        true
        });

    m_availableModules.push_back({
        "Audio Receiver",
        [](Entity* e) { e->AddModule<AudioReceiverModule>(); },
        [](Entity* e) { return e->HasModule<AudioReceiverModule>(); }, // Usually only 1 pair of ears per entity
        [](Entity* e) {},
        true
        });

    // 2. MULTIPLES ALLOWED (Always return false so they NEVER hide from the menu)
    m_availableModules.push_back({
        "Light",
        [](Entity* e) { e->AddModule<LightModule>(); },
        [](Entity* e) { return false; }, // Always false -> Can add infinitely!
        [](Entity* e) {},
        true
        });

    m_availableModules.push_back({
        "Box Collider",
        [](Entity* e) { e->AddModule<BoxColliderModule>(); },
        [](Entity* e) { return false; },
        [](Entity* e) {},
        true
        });

    m_availableModules.push_back({
        "Sphere Collider",
        [](Entity* e) { e->AddModule<SphereColliderModule>(); },
        [](Entity* e) { return false; },
        [](Entity* e) {},
        true
        });

    m_availableModules.push_back({
        "Capsule Collider",
        [](Entity* e) { e->AddModule<CapsuleColliderModule>(); },
        [](Entity* e) { return false; },
        [](Entity* e) {},
        true
        });

    m_availableModules.push_back({
        "Audio Source",
        [](Entity* e) { e->AddModule<AudioSourceModule>(); },
        [](Entity* e) { return false; },
        [](Entity* e) {},
        true
        });
}

void PropertiesPanel::Draw() {
    ImGui::Begin(GetPanelName());

    if (m_selectedEntities.empty()) {
        ImGui::Text("No entity selected.");
        ImGui::End();
        return;
    }

    Entity* entity = m_stage.GetEntity(m_selectedEntities[0]);
    if (!entity) {
        ImGui::End();
        return;
    }

    // --- ENTITY HEADER & NAME ---
    updateEntityNameBuffer(entity);
    if (ImGui::InputText("Name", m_entityNameBuffer, sizeof(m_entityNameBuffer))) {
        entity->SetName(m_entityNameBuffer);
    }

    drawAddModuleMenu(entity);
    ImGui::Separator();


    // ==========================================
    // 1. SINGLETON MODULES (Uses GetModule<T>)
    // ==========================================

    // Transform (Cannot be removed)
    if (auto* transform = entity->GetModule<TransformModule>()) {
        drawModuleHeader(entity, "Transform", false, nullptr);

        glm::vec3 pos = transform->GetPosition();
        if (ImGui::DragFloat3("Position", &pos[0], 0.1f)) transform->SetPosition(pos);

        glm::vec3 rotEuler = glm::degrees(glm::eulerAngles(transform->GetRotation()));
        if (ImGui::DragFloat3("Rotation", &rotEuler[0], 0.1f)) transform->SetRotation(glm::quat(glm::radians(rotEuler)));

        glm::vec3 scale = transform->GetScale();
        if (ImGui::DragFloat3("Scale", &scale[0], 0.1f)) transform->SetScale(scale);
    }

    // RigidBody
    if (auto* rb = entity->GetModule<RigidBodyModule>()) {
        drawModuleHeader(entity, "RigidBody", true, [entity, rb]() { entity->RemoveModuleInstance(rb); });

        const char* motionTypes[] = { "Static", "Kinematic", "Dynamic" };
        int currentMotion = static_cast<int>(rb->motionType);
        if (ImGui::Combo("Motion Type", &currentMotion, motionTypes, 3)) {
            rb->motionType = static_cast<MotionType>(currentMotion);
        }

        ImGui::DragFloat("Mass", &rb->mass, 0.1f, 0.0f);
        ImGui::DragFloat("Friction", &rb->friction, 0.05f, 0.0f, 1.0f);
        ImGui::DragFloat("Restitution", &rb->restitution, 0.05f, 0.0f, 1.0f);
    }

    // Render
    if (auto* render = entity->GetModule<RenderModule>()) {
        drawModuleHeader(entity, "Render", true, [entity, render]() { entity->RemoveModuleInstance(render); });

        ImGui::Checkbox("Visible", &render->visible);
        ImGui::Checkbox("Casts Shadows", &render->castsShadows);
        ImGui::Checkbox("Receives Shadows", &render->receivesShadows);

        // Note: Call your custom material/model asset slot functions here if you have them!
    }

    // Camera
    if (auto* cam = entity->GetModule<CameraModule>()) {
        drawModuleHeader(entity, "Camera", true, [entity, cam]() { entity->RemoveModuleInstance(cam); });

        ImGui::Checkbox("Is Primary", &cam->isPrimary);
        ImGui::DragFloat("FOV", &cam->fov, 0.1f, 1.0f, 180.0f);
        ImGui::DragFloat("Near Plane", &cam->nearPlane, 0.1f);
        ImGui::DragFloat("Far Plane", &cam->farPlane, 1.0f);
    }

    // Audio Receiver (Ears)
    if (auto* receiver = entity->GetModule<AudioReceiverModule>()) {
        drawModuleHeader(entity, "Audio Receiver", true, [entity, receiver]() { entity->RemoveModuleInstance(receiver); });
        ImGui::Checkbox("Is Active", &receiver->isActive);
    }


    // ==========================================
    // 2. MULTIPLE MODULES (Uses GetModules<T>)
    // ==========================================

    // LIGHTS
    int lightIndex = 0;
    for (auto* light : entity->GetModules<LightModule>()) {
        ImGui::PushID(lightIndex++); // Unique ID for ImGui
        drawModuleHeader(entity, "Light", true, [entity, light]() { entity->RemoveModuleInstance(light); });

        const char* lightTypes[] = { "Directional", "Point", "Spot" };
        int currentType = static_cast<int>(light->type);
        if (ImGui::Combo("Type", &currentType, lightTypes, 3)) {
            light->type = static_cast<LightType>(currentType);
        }

        ImGui::ColorEdit3("Color", &light->color[0]);
        ImGui::DragFloat("Intensity", &light->intensity, 0.1f, 0.0f);
        ImGui::Checkbox("Enabled", &light->enabled);
        ImGui::Checkbox("Cast Shadows", &light->castShadows);

        if (light->type == LightType::Point || light->type == LightType::Spot) {
            ImGui::DragFloat("Constant", &light->constant, 0.01f);
            ImGui::DragFloat("Linear", &light->linear, 0.01f);
            ImGui::DragFloat("Quadratic", &light->quadratic, 0.001f);
            ImGui::DragFloat("Radius", &light->radius, 0.5f);
        }

        if (light->type == LightType::Spot) {
            ImGui::DragFloat("CutOff", &light->cutOff, 0.5f, 0.0f, 90.0f);
            ImGui::DragFloat("Outer CutOff", &light->outerCutOff, 0.5f, 0.0f, 90.0f);
        }
        ImGui::PopID();
    }

    // BOX COLLIDERS
    int boxIndex = 0;
    for (auto* box : entity->GetModules<BoxColliderModule>()) {
        ImGui::PushID(boxIndex++);
        drawModuleHeader(entity, "Box Collider", true, [entity, box]() { entity->RemoveModuleInstance(box); });

        ImGui::DragFloat3("Half Extents", &box->halfExtents[0], 0.1f, 0.01f);
        ImGui::DragFloat3("Offset", &box->offset[0], 0.1f);
        ImGui::PopID();
    }

    // SPHERE COLLIDERS
    int sphereIndex = 0;
    for (auto* sphere : entity->GetModules<SphereColliderModule>()) {
        ImGui::PushID(sphereIndex++);
        drawModuleHeader(entity, "Sphere Collider", true, [entity, sphere]() { entity->RemoveModuleInstance(sphere); });

        ImGui::DragFloat("Radius", &sphere->radius, 0.1f, 0.01f);
        ImGui::DragFloat3("Offset", &sphere->offset[0], 0.1f);
        ImGui::PopID();
    }

    // CAPSULE COLLIDERS
    int capsuleIndex = 0;
    for (auto* capsule : entity->GetModules<CapsuleColliderModule>()) {
        ImGui::PushID(capsuleIndex++);
        drawModuleHeader(entity, "Capsule Collider", true, [entity, capsule]() { entity->RemoveModuleInstance(capsule); });

        ImGui::DragFloat("Radius", &capsule->radius, 0.1f, 0.01f);
        ImGui::DragFloat("Half Height", &capsule->halfHeight, 0.1f, 0.01f);
        ImGui::DragFloat3("Offset", &capsule->offset[0], 0.1f);
        ImGui::Checkbox("Is Horizontal", &capsule->isHorizontal);
        ImGui::PopID();
    }

    // AUDIO SOURCES
    int audioIndex = 0;
    for (auto* source : entity->GetModules<AudioSourceModule>()) {
        ImGui::PushID(audioIndex++);
        drawModuleHeader(entity, "Audio Source", true, [entity, source]() { entity->RemoveModuleInstance(source); });

        // Note: Add your custom DrawAssetSlot for audioFilePath here if applicable!

        ImGui::DragFloat("Volume", &source->volume, 0.05f, 0.0f, 5.0f);
        ImGui::DragFloat("Pitch", &source->pitch, 0.05f, 0.1f, 3.0f);
        ImGui::Checkbox("Loop", &source->loop);
        ImGui::Checkbox("Play on Awake", &source->playOnAwake);

        ImGui::Checkbox("Spatial Audio", &source->isSpatial);
        if (source->isSpatial) {
            ImGui::DragFloat("Min Distance", &source->minDistance, 0.1f, 0.0f);
            ImGui::DragFloat("Max Distance", &source->maxDistance, 0.1f, 0.0f);
        }
        ImGui::PopID();
    }

    ImGui::End();
}

bool PropertiesPanel::DrawAssetSlot(const char* label, const char* assetType, std::string& currentPath) {
    bool valueChanged = false;

    ImGui::PushID(label);
    ImGui::Text("%s", label);

    std::string displayPath = currentPath.empty() ? "None (Click or Drag)" : fs::path(currentPath).filename().string();

    if (ImGui::Button(displayPath.c_str(), ImVec2(ImGui::GetContentRegionAvail().x - 60.0f, 0))) {
        ImGui::OpenPopup("AssetPickerPopup");
    }

    if (ImGui::BeginDragDropTarget()) {
        if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(assetType)) {
            currentPath = static_cast<const char*>(payload->Data);
            valueChanged = true;
        }
        ImGui::EndDragDropTarget();
    }

    ImGui::SameLine();
    if (ImGui::Button("Clear")) {
        currentPath = "";
        valueChanged = true;
    }

    if (ImGui::BeginPopup("AssetPickerPopup")) {
        ImGui::TextDisabled("Select %s", label);
        ImGui::Separator();

        std::vector<std::string> validExts;
        if (strcmp(assetType, "SOUND_ASSET") == 0) validExts = { ".wav", ".mp3", ".ogg" };
        else if (strcmp(assetType, "TEXTURE_ASSET") == 0) validExts = { ".png", ".jpg", ".jpeg", ".tga", ".bmp" };
        else if (strcmp(assetType, "MODEL_ASSET") == 0) validExts = { ".glb", ".gltf", ".obj", ".fbx" };

        if (fs::exists("assets")) {
            for (const auto& entry : fs::recursive_directory_iterator("assets")) {
                if (entry.is_regular_file()) {
                    std::string ext = entry.path().extension().string();
                    std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);

                    if (std::find(validExts.begin(), validExts.end(), ext) != validExts.end()) {
                        if (ImGui::Selectable(entry.path().filename().string().c_str())) {
                            std::string cleanPath = entry.path().string();
                            std::replace(cleanPath.begin(), cleanPath.end(), '\\', '/');
                            currentPath = cleanPath;
                            valueChanged = true;
                        }
                    }
                }
            }
        }
        ImGui::EndPopup();
    }
    ImGui::PopID();
    return valueChanged;
}

// ---------------------------------------------------------
// Original Helper Functions Kept Intact Below
// ---------------------------------------------------------

void PropertiesPanel::drawMaterialEditor(RenderModule* renderModule) {
    if (!renderModule->material) {
        renderModule->material = std::make_shared<Material>();
        renderModule->material->shader = m_mainShader;
    }

    Material* mat = renderModule->material.get();
    MaterialData& data = mat->data;

    ImGui::Text("Material");

    char nameBuffer[128];
    strncpy(nameBuffer, data.name.c_str(), sizeof(nameBuffer) - 1);
    if (ImGui::InputText("Name##Material", nameBuffer, sizeof(nameBuffer))) {
        data.name = nameBuffer;
    }

    if (ImGui::Button("Save Material##SaveMat")) {
        std::string savePath = "assets/materials/" + data.name + ".mat";
        mat->UpdateData();
        MaterialLoader::saveMaterial(savePath, data);
    }
    ImGui::SameLine();

    if (ImGui::Button("Load Material##LoadMat")) {
        std::string path;
        if (FileDialog::getPath(path)) {
            auto matData = MaterialLoader::loadMaterialData(path);
            if (matData.has_value()) {
                mat->data = matData.value();
                mat->LoadTextures();
            }
        }
    }

    if (ImGui::BeginDragDropTarget()) {
        if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("MATERIAL_ASSET")) {
            std::string path = static_cast<const char*>(payload->Data);
            auto matData = MaterialLoader::loadMaterialData(path);
            if (matData.has_value()) {
                mat->data = matData.value();
                mat->LoadTextures();
            }
        }
        ImGui::EndDragDropTarget();
    }

    ImGui::Separator();

    if (ImGui::CollapsingHeader("Albedo", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::ColorEdit4("Color##Albedo", &data.albedoColor[0]);
        drawTextureSlot("Albedo Texture", data.albedoTexture, mat->albedoTexture, data.useAlbedoTexture, TextureType::Albedo);
    }
    if (ImGui::CollapsingHeader("Normal")) {
        ImGui::SliderFloat("Strength##Normal", &data.normalStrength, 0.0f, 2.0f);
        drawTextureSlot("Normal Map", data.normalTexture, mat->normalTexture, data.useNormalTexture, TextureType::Normal);
    }
    if (ImGui::CollapsingHeader("Metallic & Roughness", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::SliderFloat("Metallic", &data.metallic, 0.0f, 1.0f);
        drawTextureSlot("Metallic Map", data.metallicTexture, mat->metallicTexture, data.useMetallicTexture, TextureType::Metallic);
        ImGui::SliderFloat("Roughness", &data.roughness, 0.0f, 1.0f);
        drawTextureSlot("Roughness Map", data.roughnessTexture, mat->roughnessTexture, data.useRoughnessTexture, TextureType::Roughness);
    }
    if (ImGui::CollapsingHeader("Ambient Occlusion")) {
        ImGui::SliderFloat("AO##Value", &data.ao, 0.0f, 1.0f);
        drawTextureSlot("AO Map", data.aoTexture, mat->aoTexture, data.useAOTexture, TextureType::AO);
    }
    if (ImGui::CollapsingHeader("Emissive")) {
        ImGui::ColorEdit3("Color##Emissive", &data.emissiveColor[0]);
        ImGui::SliderFloat("Strength##Emissive", &data.emissiveStrength, 0.0f, 10.0f);
        drawTextureSlot("Emissive Map", data.emissiveTexture, mat->emissiveTexture, data.useEmissiveTexture, TextureType::Emissive);
    }
    if (ImGui::CollapsingHeader("Additional Settings")) {
        ImGui::SliderFloat("Alpha Cutoff", &data.alphaCutoff, 0.0f, 1.0f);
        ImGui::Checkbox("Double Sided", &data.doubleSided);
    }
}

void PropertiesPanel::drawTextureSlot(const char* label, std::string& texturePath, std::shared_ptr<Texture>& texture, bool& useTexture, TextureType type) {
    ImGui::PushID(label);
    const char* displayText = texture ? texture->GetPath().c_str() : "None";
    ImGui::Text("  %s: %s", label, displayText);

    if (ImGui::Button("Load...##Texture")) {
        std::string path;
        if (FileDialog::getPath(path)) {
            try {
                texture = std::make_shared<Texture>(path, type);
                texturePath = path;
                useTexture = true;
            }
            catch (...) {}
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Clear##Texture")) {
        texture.reset();
        texturePath.clear();
        useTexture = false;
    }

    if (ImGui::BeginDragDropTarget()) {
        if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("TEXTURE_ASSET")) {
            std::string path = static_cast<const char*>(payload->Data);
            try {
                texture = std::make_shared<Texture>(path, type);
                texturePath = path;
                useTexture = true;
            }
            catch (...) {}
        }
        ImGui::EndDragDropTarget();
    }
    ImGui::PopID();
}

void PropertiesPanel::drawAddModuleMenu(Entity* entity) {
    bool hasAddableModules = false;
    for (const auto& moduleOption : m_availableModules) {
        if (!moduleOption.hasFunction(entity)) {
            hasAddableModules = true;
            break;
        }
    }

    if (!hasAddableModules) {
        ImGui::TextDisabled("All modules added");
        return;
    }

    if (ImGui::Button("Add Module", ImVec2(-1, 0))) ImGui::OpenPopup("AddModulePopup");

    if (ImGui::BeginPopup("AddModulePopup")) {
        ImGui::SeparatorText("Available Modules");
        for (const auto& moduleOption : m_availableModules) {
            if (!moduleOption.hasFunction(entity)) {
                if (ImGui::MenuItem(moduleOption.name.c_str())) moduleOption.addFunction(entity);
            }
        }
        ImGui::EndPopup();
    }
}

void PropertiesPanel::updateEntityNameBuffer(Entity* entity) {
    if (!entity) return;
    strncpy(m_entityNameBuffer, entity->GetName().c_str(), sizeof(m_entityNameBuffer) - 1);
    m_entityNameBuffer[sizeof(m_entityNameBuffer) - 1] = '\0';
}

void PropertiesPanel::drawModuleHeader(Entity* entity, const std::string& moduleName, bool canRemove, std::function<void()> removeFunction) {
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(4, 4));
    const float buttonWidth = 60.0f;
    const float spacing = 8.0f;

    ImGui::AlignTextToFramePadding();
    ImGui::Text("%s", moduleName.c_str());

    if (canRemove) {
        ImGui::SameLine(ImGui::GetContentRegionAvail().x - buttonWidth + spacing);
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.8f, 0.2f, 0.2f, 0.6f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.9f, 0.3f, 0.3f, 0.8f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.7f, 0.1f, 0.1f, 1.0f));

        std::string buttonLabel = "Remove##" + moduleName;
        if (ImGui::Button(buttonLabel.c_str(), ImVec2(buttonWidth, 0))) {
            if (removeFunction) removeFunction();
        }
        ImGui::PopStyleColor(3);
    }
    ImGui::PopStyleVar();
    ImGui::Spacing();
}