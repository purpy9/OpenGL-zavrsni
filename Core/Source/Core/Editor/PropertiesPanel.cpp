#include "PropertiesPanel.h"
#include "FileDialog.h"
#include "imgui.h"
#include "miniaudio.h"

#include "../Assets/MaterialLoader.h"
#include "../Assets/AssetManager.h"
#include "../Commands/LightCommand.h"
#include "../ECS/Stage.h"
#include "../ECS/Entity.h"
#include "../ECS/RenderModule.h"
#include "../ECS/TransformModule.h"
#include "../ECS/LightModule.h"
#include "../ECS/AudioModules.h"
#include "../ECS/CameraModule.h"
#include "../Graphics/Material.h"
#include "../Graphics/Shader.h"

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
    EntityID& entityPendingModelLoad,
    CommandHistory& commandHistory)
    : m_stage(stage)
    , m_selectedEntities(selectedEntities)
    , m_mainShader(mainShader)
    , m_assetManager(assetManager)
    , m_entityPendingModelLoad(entityPendingModelLoad)
    , m_commandHistory(commandHistory) {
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
        bool removeTransform = false;
        drawModuleHeader(entity, "Transform", false, [&]() { removeTransform = true; });

        // --- 1. POSITION ---
        glm::vec3 pos = transform->GetPosition();
        if (ImGui::DragFloat3("Position", glm::value_ptr(pos), 0.1f)) {
            transform->SetPosition(pos);
        }
        if (ImGui::IsItemActivated()) {
            m_dragInitialState = { transform->GetPosition(), transform->GetRotation(), transform->GetScale() };
        }
        if (ImGui::IsItemDeactivatedAfterEdit()) {
            TransformCommand::TransformData newData = { transform->GetPosition(), transform->GetRotation(), transform->GetScale() };

            // Wrap the single change in a vector!
            std::vector<TransformCommand::TransformChange> changes = {
                { entity->GetId(), m_dragInitialState, newData }
            };
            m_commandHistory.ExecuteCommand(std::make_unique<TransformCommand>(m_stage, changes));
        }

        // --- 2. ROTATION ---
        // Convert Quaternion to Euler degrees for the UI
        glm::vec3 eulerRot = glm::degrees(glm::eulerAngles(transform->GetRotation()));
        if (ImGui::DragFloat3("Rotation", glm::value_ptr(eulerRot), 0.5f)) {
            // Your SetRotation function already has an overload that takes degrees!
            transform->SetRotation(eulerRot);
        }
        if (ImGui::IsItemActivated()) {
            m_dragInitialState = { transform->GetPosition(), transform->GetRotation(), transform->GetScale() };
        }
        if (ImGui::IsItemDeactivatedAfterEdit()) {
            TransformCommand::TransformData newData = { transform->GetPosition(), transform->GetRotation(), transform->GetScale() };

            // Wrap the single change in a vector!
            std::vector<TransformCommand::TransformChange> changes = {
                { entity->GetId(), m_dragInitialState, newData }
            };
            m_commandHistory.ExecuteCommand(std::make_unique<TransformCommand>(m_stage, changes));
        }

        // --- 3. SCALE ---
        glm::vec3 scale = transform->GetScale();
        if (ImGui::DragFloat3("Scale", glm::value_ptr(scale), 0.1f)) {
            transform->SetScale(scale);
        }
        if (ImGui::IsItemActivated()) {
            m_dragInitialState = { transform->GetPosition(), transform->GetRotation(), transform->GetScale() };
        }
        if (ImGui::IsItemDeactivatedAfterEdit()) {
            TransformCommand::TransformData newData = { transform->GetPosition(), transform->GetRotation(), transform->GetScale() };

            // Wrap the single change in a vector!
            std::vector<TransformCommand::TransformChange> changes = {
                { entity->GetId(), m_dragInitialState, newData }
            };
            m_commandHistory.ExecuteCommand(std::make_unique<TransformCommand>(m_stage, changes));
        }

        ImGui::Separator();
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
        ImGui::DragFloat("Bounciness", &rb->restitution, 0.05f, 0.0f, 1.0f);
        ImGui::Checkbox("Continuous Collision (CCD)", &rb->useCCD);
    }

// Render
    if (auto* render = entity->GetModule<RenderModule>()) {
        drawModuleHeader(entity, "Render", true, [entity, render]() { entity->RemoveModuleInstance(render); });

        if (!render->material) {
            render->material = std::make_shared<Material>();
            render->material->shader = m_mainShader;
            render->material->data.albedoColor = glm::vec4(1.0f);
        }

        ImGui::Checkbox("Visible", &render->visible);
        ImGui::Checkbox("Casts Shadows", &render->castsShadows);
        ImGui::Checkbox("Receives Shadows", &render->receivesShadows);

        std::string modelPath = render->model ? render->model->GetPath() : "";

        // Listen for "MODEL_ASSET"
        if (DrawAssetSlot("Model", "Model", "MODEL_ASSET", modelPath)) {
            if (!modelPath.empty()) {
                render->modelPath = modelPath; // <--- ADD THIS LINE!
                m_entityPendingModelLoad = entity->GetId();
                m_assetManager.loadAsset(modelPath);
            }
            else {
                render->model = nullptr;
                render->modelPath = ""; // <--- ADD THIS LINE!
            }
        }

        if (ImGui::TreeNode("Material")) {
            drawMaterialEditor(render);
            ImGui::TreePop();
        }
    }

    // Camera
    if (auto* cam = entity->GetModule<CameraModule>()) {
        drawModuleHeader(entity, "Camera", true, [entity, cam]() { entity->RemoveModuleInstance(cam); });

        ImGui::Checkbox("Is Primary", &cam->isPrimary);
        ImGui::DragFloat("FOV", &cam->fov, 0.1f, 1.0f, 180.0f);
        ImGui::DragFloat("Near Plane", &cam->nearPlane, 0.1f);
        ImGui::DragFloat("Far Plane", &cam->farPlane, 1.0f);
    }

    // ==========================================
    // 2. MULTIPLE MODULES (Uses GetModules<T>)
    // ==========================================

    // ==========================================
    // LIGHT MODULE
    // ==========================================
    if (auto* light = entity->GetModule<LightModule>()) {
        bool removeLight = false;
        drawModuleHeader(entity, "Light", true, [&]() { removeLight = true; });

        // Helper lambda to cleanly track undo/redo for sliders
        auto trackLightChanges = [&]() {
            if (ImGui::IsItemActivated()) {
                m_lightInitialState = *light;
            }
            if (ImGui::IsItemDeactivatedAfterEdit()) {
                m_commandHistory.ExecuteCommand(std::make_unique<LightCommand>(
                    m_stage, entity->GetId(), m_lightInitialState, *light
                ));
            }
            };

        const char* lightTypes[] = { "Directional", "Point", "Spot" };
        int currentType = static_cast<int>(light->type);
        if (ImGui::Combo("Type", &currentType, lightTypes, IM_ARRAYSIZE(lightTypes))) {
            // Checkboxes and Combos trigger instantly, so we record manually before and after
            m_lightInitialState = *light;
            light->type = static_cast<LightType>(currentType);
            m_commandHistory.ExecuteCommand(std::make_unique<LightCommand>(m_stage, entity->GetId(), m_lightInitialState, *light));
        }

        bool enabled = light->enabled;
        if (ImGui::Checkbox("Enabled", &enabled)) {
            m_lightInitialState = *light;
            light->enabled = enabled;
            m_commandHistory.ExecuteCommand(std::make_unique<LightCommand>(m_stage, entity->GetId(), m_lightInitialState, *light));
        }

        bool castShadows = light->castShadows;
        if (ImGui::Checkbox("Cast Shadows", &castShadows)) {
            m_lightInitialState = *light;
            light->castShadows = castShadows;
            m_commandHistory.ExecuteCommand(std::make_unique<LightCommand>(m_stage, entity->GetId(), m_lightInitialState, *light));
        }

        ImGui::ColorEdit3("Color", glm::value_ptr(light->color));
        trackLightChanges(); // Automatically handles the click & drag for color!

        ImGui::DragFloat("Intensity", &light->intensity, 0.1f, 0.0f, 100.0f);
        trackLightChanges();

        if (light->type == LightType::Point || light->type == LightType::Spot) {
            ImGui::DragFloat("Radius", &light->radius, 0.1f, 0.1f, 1000.0f);
            trackLightChanges();
        }

        if (light->type == LightType::Spot) {
            ImGui::DragFloat("Inner CutOff", &light->cutOff, 0.5f, 0.0f, light->outerCutOff);
            trackLightChanges();
            ImGui::DragFloat("Outer CutOff", &light->outerCutOff, 0.5f, light->cutOff, 90.0f);
            trackLightChanges();
        }

        if (removeLight) {
            entity->RemoveModuleInstance(light);
        }
        ImGui::Separator();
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

        if (DrawAssetSlot("Audio File", "Audio", "SOUND_ASSET", source->audioFilePath)) {
            m_assetManager.loadAsset(source->audioFilePath);
        }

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

bool PropertiesPanel::DrawAssetSlot(const char* label, const char* displayType, const char* payloadID, std::string& assetPath) {
    bool valueChanged = false;

    ImGui::Text("%s", label);
    ImGui::SameLine(100.0f);

    std::string displayPath = assetPath.empty() ? std::string("[ Drop / Click for ") + displayType + " ]" : assetPath;

    char dummyBuffer[256];
    strncpy(dummyBuffer, displayPath.c_str(), sizeof(dummyBuffer));

    ImGui::PushItemWidth(-1);
    ImGui::InputText((std::string("##") + label).c_str(), dummyBuffer, sizeof(dummyBuffer), ImGuiInputTextFlags_ReadOnly);
    ImGui::PopItemWidth();

    // ---> NEW: Click the text box to open the popup list! <---
    if (ImGui::IsItemClicked()) {
        ImGui::OpenPopup((std::string("SelectAsset_") + label).c_str());
    }

    if (ImGui::BeginDragDropTarget()) {
        if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(payloadID)) {
            assetPath = (const char*)payload->Data;
            valueChanged = true;
        }
        ImGui::EndDragDropTarget();
    }

    // ---> NEW: The File Scanner Popup Menu <---
    if (ImGui::BeginPopup((std::string("SelectAsset_") + label).c_str())) {
        ImGui::TextDisabled("Select %s", displayType);
        ImGui::Separator();

        auto scanDir = [&](const std::string& dir) {
            if (!std::filesystem::exists(dir)) return;
            for (const auto& entry : std::filesystem::recursive_directory_iterator(dir)) {
                if (entry.is_regular_file()) {
                    std::string ext = entry.path().extension().string();
                    if (!ext.empty()) ext = ext.substr(1);
                    std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);

                    std::string pid(payloadID);
                    bool match = false;
                    if (pid == "MODEL_ASSET") match = (ext == "gltf" || ext == "glb" || ext == "obj" || ext == "fbx");
                    else if (pid == "TEXTURE_ASSET") match = (ext == "png" || ext == "jpg" || ext == "jpeg" || ext == "bmp" || ext == "tga");
                    else if (pid == "SOUND_ASSET") match = (ext == "wav" || ext == "mp3" || ext == "ogg");
                    else if (pid == "MATERIAL_ASSET") match = (ext == "mat" || ext == "material" || ext == "json");

                    if (match) {
                        std::string p = entry.path().string();
                        std::replace(p.begin(), p.end(), '\\', '/'); // Standardize slashes

                        // THE FIX: Combine the Filename (visible) with the Full Path (hidden ID)
                        std::string uniqueLabel = entry.path().filename().string() + "##" + p;

                        if (ImGui::Selectable(uniqueLabel.c_str())) {
                            assetPath = p;
                            valueChanged = true;
                        }
                        if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", p.c_str());
                    }
                }
            }
            };

        // Scan both standard folders
        scanDir("assets");

        ImGui::Separator();
        if (ImGui::Selectable("None / Clear")) {
            assetPath = "";
            valueChanged = true;
        }

        ImGui::EndPopup();
    }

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
    // Route it straight through our Universal Asset Slot!
    if (DrawAssetSlot(label, "Texture", "TEXTURE_ASSET", texturePath)) {
        if (texturePath.empty()) {
            texture.reset();
            useTexture = false;
        }
        else {
            try {
                texture = std::make_shared<Texture>(texturePath, type);
                useTexture = true;
            }
            catch (...) {}
        }
    }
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