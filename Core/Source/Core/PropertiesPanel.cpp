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
    m_availableModules.push_back({
        "Transform Module",
        [](Entity* entity) {},
        [](Entity* entity) { return entity->HasModule<TransformModule>(); },
        [](Entity* entity) {},
        false
        });

    m_availableModules.push_back({
        "Render Module",
        [this](Entity* entity) {
            auto& render = entity->AddModule<RenderModule>();
            render.material = std::make_shared<Material>();
            render.material->shader = m_mainShader;
        },
        [](Entity* entity) { return entity->HasModule<RenderModule>(); },
        [](Entity* entity) { entity->RemoveModule<RenderModule>(); },
        true
        });

    m_availableModules.push_back({
        "Light Module",
        [](Entity* entity) { entity->AddModule<LightModule>(); },
        [](Entity* entity) -> bool { return entity->HasModule<LightModule>(); },
        [](Entity* entity) { entity->RemoveModule<LightModule>(); },
        true
        });

    m_availableModules.push_back({
        "Audio Receiver",
        [](Entity* entity) { entity->AddModule<AudioReceiverModule>(); },
        [](Entity* entity) -> bool { return entity->HasModule<AudioReceiverModule>(); },
        [](Entity* entity) { entity->RemoveModule<AudioReceiverModule>(); },
        true
        });

    m_availableModules.push_back({
        "Audio Source",
        [](Entity* entity) { entity->AddModule<AudioSourceModule>(); },
        [](Entity* entity) -> bool { return entity->HasModule<AudioSourceModule>(); },
        [](Entity* entity) { entity->RemoveModule<AudioSourceModule>(); },
        true
        });

    m_availableModules.push_back({
        "Camera Module",
        [](Entity* entity) { entity->AddModule<CameraModule>(); },
        [](Entity* entity) -> bool { return entity->HasModule<CameraModule>(); },
        [](Entity* entity) { entity->RemoveModule<CameraModule>(); },
        true
        });

    m_availableModules.push_back({
        "Rigidbody Module",
        [](Entity* entity) {
            entity->AddModule<RigidBodyModule>();
            if (!entity->HasModule<BoxColliderModule>() &&
                !entity->HasModule<SphereColliderModule>() &&
                !entity->HasModule<CapsuleColliderModule>())
                entity->AddModule<BoxColliderModule>();
        },
        [](Entity* entity) -> bool { return entity->HasModule<RigidBodyModule>(); },
        [](Entity* entity) { entity->RemoveModule<RigidBodyModule>(); },
        true
        });

    m_availableModules.push_back({
        "Box Collider Module",
        [](Entity* entity) { entity->AddModule<BoxColliderModule>(); },
        [](Entity* entity) -> bool { return entity->HasModule<BoxColliderModule>(); },
        [](Entity* entity) { entity->RemoveModule<BoxColliderModule>(); },
        true
        });

    m_availableModules.push_back({
        "Sphere Collider",
        [](Entity* e) { e->AddModule<SphereColliderModule>(); },
        [](Entity* e) { return e->HasModule<SphereColliderModule>(); },
        [](Entity* e) { e->RemoveModule<SphereColliderModule>(); },
        true
        });

    m_availableModules.push_back({
        "Capsule Collider",
        [](Entity* e) { e->AddModule<CapsuleColliderModule>(); },
        [](Entity* e) { return e->HasModule<CapsuleColliderModule>(); },
        [](Entity* e) { e->RemoveModule<CapsuleColliderModule>(); },
        true
        });
}

void PropertiesPanel::Draw() {
    ImGui::Begin(GetPanelName());
    {
        if (!m_selectedEntities.empty()) {
            Entity* entity = m_stage.GetEntity(m_selectedEntities.back());
            if (entity) {
                if (m_selectedEntities.size() > 1) ImGui::Text("%zu entities selected", m_selectedEntities.size());

                if (m_lastSelectedEntity != m_selectedEntities.back() || entity->GetName() != std::string(m_entityNameBuffer)) {
                    updateEntityNameBuffer(entity);
                    m_lastSelectedEntity = m_selectedEntities.back();
                }

                ImGui::AlignTextToFramePadding();
                ImGui::Text("Name:");
                ImGui::SameLine();
                ImGui::PushItemWidth(-1);
                if (ImGui::InputText("##EntityName", m_entityNameBuffer, sizeof(m_entityNameBuffer), ImGuiInputTextFlags_EnterReturnsTrue)) {
                    entity->SetName(std::string(m_entityNameBuffer));
                }
                if (ImGui::IsItemDeactivatedAfterEdit()) entity->SetName(std::string(m_entityNameBuffer));
                ImGui::PopItemWidth();

                ImGui::Separator();

                // ==========================================
                // TRANSFORM MODULE
                // ==========================================
                if (auto transformModule = entity->GetModule<TransformModule>()) {
                    drawModuleHeader(entity, "Transform Module", false, nullptr);
                    if (ImGui::CollapsingHeader("##TransformModule", ImGuiTreeNodeFlags_DefaultOpen)) {
                        glm::vec3 pos = transformModule->GetPosition();
                        if (ImGui::DragFloat3("Position", &pos[0], 0.1f)) transformModule->SetPosition(pos);

                        glm::vec3 eulerRot = glm::degrees(glm::eulerAngles(transformModule->GetRotation()));
                        if (ImGui::DragFloat3("Rotation", &eulerRot[0], 1.0f)) transformModule->SetRotation(glm::quat(glm::radians(eulerRot)));

                        glm::vec3 scale = transformModule->GetScale();
                        if (ImGui::DragFloat3("Scale", &scale[0], 0.1f)) transformModule->SetScale(scale);
                    }
                }

                // ==========================================
                // RENDER MODULE
                // ==========================================
                if (auto* renderModule = entity->GetModule<RenderModule>()) {
                    bool shouldRemove = false;
                    drawModuleHeader(entity, "Render Module", true, [&shouldRemove]() { shouldRemove = true; });

                    if (!shouldRemove) {
                        if (ImGui::CollapsingHeader("##RenderModule", ImGuiTreeNodeFlags_DefaultOpen)) {
                            ImGui::Checkbox("Visible", &renderModule->visible);
                            ImGui::Separator();

                            // 1. Get the current model's path (if one is loaded)
                            std::string currentModelPath = renderModule->model ? renderModule->model->GetPath() : "";

                            // 2. The Universal Asset Slot!
                            if (DrawAssetSlot("3D Model", "MODEL_ASSET", currentModelPath)) {
                                if (currentModelPath.empty()) {
                                    // User clicked 'Clear', so we delete the model reference
                                    renderModule->model.reset();
                                }
                                else {
                                    // User dropped a new model or picked one from the popup!
                                    m_entityPendingModelLoad = entity->GetId();
                                    m_assetManager.loadAssetAsync(currentModelPath);
                                }
                            }

                            ImGui::Separator();
                            drawMaterialEditor(renderModule);
                        }
                    }
                    else {
                        entity->RemoveModule<RenderModule>();
                    }
                }

                // ==========================================
                // LIGHT MODULE
                // ==========================================
                if (auto* lightModule = entity->GetModule<LightModule>()) {
                    bool shouldRemove = false;
                    drawModuleHeader(entity, "Light Module", true, [&]() { shouldRemove = true; });

                    if (!shouldRemove) {
                        if (ImGui::CollapsingHeader("##LightSettings", ImGuiTreeNodeFlags_DefaultOpen)) {
                            ImGui::Checkbox("Enabled", &lightModule->enabled);
                            ImGui::Checkbox("Cast Shadows", &lightModule->castShadows);

                            const char* lightTypes[] = { "Directional", "Point", "Spot" };
                            int currentType = static_cast<int>(lightModule->type);
                            if (ImGui::Combo("Type", &currentType, lightTypes, IM_ARRAYSIZE(lightTypes))) {
                                lightModule->type = static_cast<LightType>(currentType);
                            }

                            ImGui::ColorEdit3("Color", glm::value_ptr(lightModule->color));
                            ImGui::DragFloat("Intensity", &lightModule->intensity, 0.05f, 0.0f, 100.0f);

                            if (lightModule->type == LightType::Point || lightModule->type == LightType::Spot) {
                                ImGui::Separator();
                                ImGui::Text("Attenuation");
                                ImGui::DragFloat("Constant", &lightModule->constant, 0.01f, 0.0f, 1.0f);
                                ImGui::DragFloat("Linear", &lightModule->linear, 0.001f, 0.0f, 1.0f);
                                ImGui::DragFloat("Quadratic", &lightModule->quadratic, 0.0001f, 0.0f, 1.0f);
                                ImGui::DragFloat("Radius", &lightModule->radius, 0.5f, 0.1f, 500.0f);
                            }

                            if (lightModule->type == LightType::Spot) {
                                ImGui::Separator();
                                ImGui::Text("Spot Cone");
                                ImGui::DragFloat("Inner Angle", &lightModule->cutOff, 0.5f, 0.0f, lightModule->outerCutOff);
                                ImGui::DragFloat("Outer Angle", &lightModule->outerCutOff, 0.5f, lightModule->cutOff, 90.0f);
                            }
                            ImGui::Spacing();
                        }
                    }
                    else {
                        entity->RemoveModule<LightModule>();
                    }
                }

                // ==========================================
                // AUDIO RECEIVER MODULE
                // ==========================================
                if (auto* receiverModule = entity->GetModule<AudioReceiverModule>()) {
                    bool shouldRemove = false;
                    drawModuleHeader(entity, "Audio Receiver", true, [&]() { shouldRemove = true; });
                    if (!shouldRemove) {
                        if (ImGui::CollapsingHeader("##AudioReceiverSettings", ImGuiTreeNodeFlags_DefaultOpen)) {
                            ImGui::Checkbox("Active Listener", &receiverModule->isActive);
                            ImGui::TextDisabled("Only one entity should be the active listener (usually camera).");
                            ImGui::Spacing();
                        }
                    }
                    else entity->RemoveModule<AudioReceiverModule>();
                }

                // ==========================================
                // AUDIO SOURCE MODULE
                // ==========================================
                if (auto* sourceModule = entity->GetModule<AudioSourceModule>()) {
                    bool shouldRemove = false;
                    drawModuleHeader(entity, "Audio Source", true, [&]() { shouldRemove = true; });

                    if (!shouldRemove) {
                        if (ImGui::CollapsingHeader("##AudioSourceSettings", ImGuiTreeNodeFlags_DefaultOpen)) {

                            // MAGIC: The universal asset slot picker!
                            if (DrawAssetSlot("Audio Clip", "SOUND_ASSET", sourceModule->audioFilePath)) {
                                if (sourceModule->_soundHandle) {
                                    ma_sound_uninit((ma_sound*)sourceModule->_soundHandle);
                                    delete (ma_sound*)sourceModule->_soundHandle;
                                    sourceModule->_soundHandle = nullptr;
                                }
                                sourceModule->_isPlaying = false;
                            }

                            ImGui::Spacing();
                            ImGui::Checkbox("Play On Awake", &sourceModule->playOnAwake);
                            ImGui::Checkbox("Loop", &sourceModule->loop);
                            ImGui::Checkbox("Spatial (3D)", &sourceModule->isSpatial);

                            ImGui::SliderFloat("Volume", &sourceModule->volume, 0.0f, 2.0f);
                            ImGui::SliderFloat("Pitch", &sourceModule->pitch, 0.1f, 3.0f);

                            if (sourceModule->isSpatial) {
                                ImGui::DragFloat("Min Distance", &sourceModule->minDistance, 0.5f, 0.0f, sourceModule->maxDistance);
                                ImGui::DragFloat("Max Distance", &sourceModule->maxDistance, 0.5f, sourceModule->minDistance, 1000.0f);
                            }

                            ImGui::Separator();
                            if (ImGui::Button(sourceModule->_isPlaying ? "Stop" : "Play", ImVec2(-1, 0))) {
                                if (!sourceModule->audioFilePath.empty()) {
                                    sourceModule->_isPlaying = !sourceModule->_isPlaying;
                                }
                            }
                            ImGui::Spacing();
                        }
                    }
                    else entity->RemoveModule<AudioSourceModule>();
                }

                // ==========================================
                // CAMERA MODULE
                // ==========================================
                if (auto* cameraModule = entity->GetModule<CameraModule>()) {
                    bool shouldRemove = false;
                    drawModuleHeader(entity, "Camera Module", true, [&]() { shouldRemove = true; });

                    if (!shouldRemove) {
                        if (ImGui::CollapsingHeader("##CameraSettings", ImGuiTreeNodeFlags_DefaultOpen)) {
                            ImGui::Checkbox("Primary Camera", &cameraModule->isPrimary);
                            ImGui::DragFloat("FOV", &cameraModule->fov, 0.5f, 10.0f, 120.0f);
                            ImGui::DragFloat("Near Plane", &cameraModule->nearPlane, 0.1f, 0.01f, 10.0f);
                            ImGui::DragFloat("Far Plane", &cameraModule->farPlane, 1.0f, 10.0f, 10000.0f);
                            ImGui::Spacing();
                        }
                    }
                    else entity->RemoveModule<CameraModule>();
                }

                // ==========================================
                                // RIGIDBODY MODULE
                                // ==========================================
                if (auto* rigidBodyModule = entity->GetModule<RigidBodyModule>()) {
                    bool shouldRemove = false;
                    drawModuleHeader(entity, "Rigidbody Module", true, [&]() { shouldRemove = true; });

                    if (!shouldRemove) {
                        if (ImGui::CollapsingHeader("##RigidbodySettings", ImGuiTreeNodeFlags_DefaultOpen)) {

                            const char* motionTypes[] = { "Static", "Kinematic", "Dynamic" };
                            int currentType = static_cast<int>(rigidBodyModule->motionType);
                            if (ImGui::Combo("Motion Type", &currentType, motionTypes, IM_ARRAYSIZE(motionTypes))) {
                                rigidBodyModule->motionType = static_cast<MotionType>(currentType);
                            }

                            ImGui::DragFloat("Mass", &rigidBodyModule->mass, 0.1f, 0.0f, 1000.0f);
                            ImGui::DragFloat("Friction", &rigidBodyModule->friction, 0.01f, 0.0f, 1.0f);
                            ImGui::DragFloat("Bounciness", &rigidBodyModule->restitution, 0.01f, 0.0f, 1.0f);
                        }
                    }
                    else entity->RemoveModule<RigidBodyModule>();
                }

                // ==========================================
                // BOX COLLIDER MODULE
                // ==========================================
                if (auto* boxColliderModule = entity->GetModule<BoxColliderModule>()) {
                    bool shouldRemove = false;
                    drawModuleHeader(entity, "Box Collider", true, [&]() { shouldRemove = true; });

                    if (!shouldRemove) {
                        if (ImGui::CollapsingHeader("##BoxColliderSettings", ImGuiTreeNodeFlags_DefaultOpen)) {
                            ImGui::DragFloat3("Half Extents", glm::value_ptr(boxColliderModule->halfExtents), 0.1f, 0.01f, 100.0f);
                        }
                    }
                    else entity->RemoveModule<BoxColliderModule>();
                }

                // ==========================================
                // SPHERE COLLIDER MODULE
                // ==========================================
                if (auto* sphereCollider = entity->GetModule<SphereColliderModule>()) {
                    bool shouldRemove = false;
                    drawModuleHeader(entity, "Sphere Collider", true, [&]() { shouldRemove = true; });

                    if (!shouldRemove) {
                        if (ImGui::CollapsingHeader("##SphereColliderSettings", ImGuiTreeNodeFlags_DefaultOpen)) {
                            ImGui::DragFloat("Radius", &sphereCollider->radius, 0.1f, 0.01f, 100.0f);
                        }
                    }
                    else entity->RemoveModule<SphereColliderModule>();
                }

                // ==========================================
                // CAPSULE COLLIDER MODULE
                // ==========================================
                if (auto* capsuleCollider = entity->GetModule<CapsuleColliderModule>()) {
                    bool shouldRemove = false;
                    drawModuleHeader(entity, "Capsule Collider", true, [&]() { shouldRemove = true; });

                    if (!shouldRemove) {
                        if (ImGui::CollapsingHeader("##CapsuleColliderSettings", ImGuiTreeNodeFlags_DefaultOpen)) {
                            ImGui::DragFloat("Radius", &capsuleCollider->radius, 0.1f, 0.01f, 100.0f);
                            ImGui::DragFloat("Half Height", &capsuleCollider->halfHeight, 0.1f, 0.01f, 100.0f);
                            ImGui::Checkbox("Horizontal", &capsuleCollider->isHorizontal);
                        }
                    }
                    else entity->RemoveModule<CapsuleColliderModule>();
                }

                ImGui::Separator();
                drawAddModuleMenu(entity);
            }
        }
        else {
            ImGui::Text("No entity selected.");
            m_lastSelectedEntity = INVALID_ENTITY_ID;
        }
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