#include "PropertiesPanel.h"
#include "Core/Stage.h"
#include "Core/Shader.h"
#include "Core/RenderModule.h"
#include "Core/TransformProcess.h"
#include "Core/Material.h"
#include "Core/MaterialLoader.h"
#include "Core/FileDialog.h"
#include "Core/AssetManager.h"
#include "imgui.h"
#include "Core/LightModule.h"
#include <glm.hpp>
#include <gtc/quaternion.hpp>
#include <gtc/type_ptr.hpp>
#include <cstring>
#include <filesystem>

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
    // Register TransformModule (cannot be removed)
    m_availableModules.push_back({
        "Transform Module",
        [](Entity* entity) { /* Transform is added by default */ },
        [](Entity* entity) { return entity->HasModule<TransformModule>(); },
        [](Entity* entity) { /* Cannot remove Transform */ },
        false
        });

    // Register RenderModule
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

    // Register LightModule
    m_availableModules.push_back({
        "Light Module",
        [](Entity* entity) { entity->AddModule<LightModule>(); },
        [](Entity* entity) -> bool { return entity->HasModule<LightModule>(); },
        [](Entity* entity) { entity->RemoveModule<LightModule>(); },
        true
        });
}

void PropertiesPanel::Draw() {
    ImGui::Begin(GetPanelName());
    {
        if (!m_selectedEntities.empty()) {
            Entity* entity = m_stage.GetEntity(m_selectedEntities.back());
            if (entity) {
                if (m_selectedEntities.size() > 1) {
                    ImGui::Text("%zu entities selected", m_selectedEntities.size());
                }

                if (m_lastSelectedEntity != m_selectedEntities.back() ||
                    entity->GetName() != std::string(m_entityNameBuffer)) {
                    updateEntityNameBuffer(entity);
                    m_lastSelectedEntity = m_selectedEntities.back();
                }

                ImGui::AlignTextToFramePadding();
                ImGui::Text("Name:");
                ImGui::SameLine();

                ImGui::PushItemWidth(-1);
                if (ImGui::InputText("##EntityName", m_entityNameBuffer, sizeof(m_entityNameBuffer),
                    ImGuiInputTextFlags_EnterReturnsTrue)) {
                    entity->SetName(std::string(m_entityNameBuffer));
                }
                if (ImGui::IsItemDeactivatedAfterEdit()) {
                    entity->SetName(std::string(m_entityNameBuffer));
                }
                ImGui::PopItemWidth();

                ImGui::Separator();

                // ==========================================
                // TRANSFORM MODULE FIX IS HERE
                // ==========================================
                if (auto transformModule = entity->GetModule<TransformModule>()) {
                    drawModuleHeader(entity, "Transform Module", false, nullptr);
                    if (ImGui::CollapsingHeader("##TransformModule", ImGuiTreeNodeFlags_DefaultOpen)) {

                        // 1. POSITION
                        glm::vec3 pos = transformModule->GetPosition();
                        if (ImGui::DragFloat3("Position", &pos[0], 0.1f)) {
                            transformModule->SetPosition(pos);
                        }

                        // 2. ROTATION
                        glm::vec3 eulerRot = glm::degrees(glm::eulerAngles(transformModule->GetRotation()));
                        if (ImGui::DragFloat3("Rotation", &eulerRot[0], 1.0f)) {
                            transformModule->SetRotation(glm::quat(glm::radians(eulerRot)));
                        }

                        // 3. SCALE
                        glm::vec3 scale = transformModule->GetScale();
                        if (ImGui::DragFloat3("Scale", &scale[0], 0.1f)) {
                            transformModule->SetScale(scale);
                        }
                    }
                }

                // Render Module
                if (auto* renderModule = entity->GetModule<RenderModule>()) {
                    bool shouldRemove = false;
                    drawModuleHeader(entity, "Render Module", true, [&shouldRemove]() {
                        shouldRemove = true;
                        });

                    if (!shouldRemove) {
                        if (ImGui::CollapsingHeader("##RenderModule", ImGuiTreeNodeFlags_DefaultOpen)) {
                            ImGui::Checkbox("Visible", &renderModule->visible);

                            // Model section
                            ImGui::Separator();
                            ImGui::Text("Model");
                            const char* modelName = renderModule->model ? "Model Loaded" : "None";
                            ImGui::Text("  %s", modelName);

                            if (ImGui::Button("Load Model...##Model")) {
                                std::string path;
                                if (FileDialog::getPath(path)) {
                                    fs::path selectedPath(path);
                                    fs::path assetsPath("assets");

                                    if (!fs::exists(assetsPath)) {
                                        fs::create_directories(assetsPath);
                                    }

                                    std::string finalPath = path;

                                    try {
                                        fs::path canonicalSelected = fs::canonical(selectedPath);
                                        fs::path canonicalAssets = fs::canonical(assetsPath);

                                        auto selectedStr = canonicalSelected.string();
                                        auto assetsStr = canonicalAssets.string();
                                        bool isInAssets = selectedStr.find(assetsStr) == 0;

                                        if (!isInAssets) {
                                            fs::path targetPath = assetsPath / selectedPath.filename();
                                            fs::copy_file(selectedPath, targetPath, fs::copy_options::overwrite_existing);
                                            std::cout << "Imported asset to: " << targetPath << std::endl;
                                            finalPath = targetPath.string();
                                        }
                                    }
                                    catch (const fs::filesystem_error& e) {
                                        std::cerr << "Failed to process asset path: " << e.what() << std::endl;
                                    }

                                    m_entityPendingModelLoad = entity->GetId();
                                    m_assetManager.loadAssetAsync(finalPath);
                                }
                            }

                            // Material section
                            ImGui::Separator();
                            drawMaterialEditor(renderModule);
                        }
                    }

                    if (shouldRemove) {
                        entity->RemoveModule<RenderModule>();
                    }
                }

                // Light Module
                if (auto* lightModule = entity->GetModule<LightModule>()) {
                    drawModuleHeader(entity, "Light Module", true, [&]() {
                        entity->RemoveModule<LightModule>();
                        });

                    if (ImGui::CollapsingHeader("##LightSettings", ImGuiTreeNodeFlags_DefaultOpen)) {
                        ImGui::Checkbox("Enabled", &lightModule->enabled);
                        ImGui::Checkbox("Cast Shadows", &lightModule->castShadows);

                        // Light Type Dropdown
                        const char* lightTypes[] = { "Directional", "Point", "Spot" };
                        int currentType = static_cast<int>(lightModule->type);
                        if (ImGui::Combo("Type", &currentType, lightTypes, IM_ARRAYSIZE(lightTypes))) {
                            lightModule->type = static_cast<LightType>(currentType);
                        }

                        ImGui::ColorEdit3("Color", glm::value_ptr(lightModule->color));
                        ImGui::DragFloat("Intensity", &lightModule->intensity, 0.05f, 0.0f, 100.0f);

                        // Show properties based on the selected light type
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

void PropertiesPanel::drawMaterialEditor(RenderModule* renderModule) {
    if (!renderModule->material) {
        renderModule->material = std::make_shared<Material>();
        renderModule->material->shader = m_mainShader;
    }

    Material* mat = renderModule->material.get();
    MaterialData& data = mat->data;

    ImGui::Text("Material");

    // Material name
    char nameBuffer[128];
    strncpy(nameBuffer, data.name.c_str(), sizeof(nameBuffer) - 1);
    if (ImGui::InputText("Name##Material", nameBuffer, sizeof(nameBuffer))) {
        data.name = nameBuffer;
    }

    // Save/Load buttons
    if (ImGui::Button("Save Material##SaveMat")) {
        std::string savePath = "assets/materials/" + data.name + ".mat";
        mat->UpdateData();
        if (MaterialLoader::saveMaterial(savePath, data)) {
            std::cout << "Saved material: " << savePath << std::endl;
        }
    }
    ImGui::SameLine();

    if (ImGui::Button("Load Material##LoadMat")) {
        std::string path;
        if (FileDialog::getPath(path)) {
            auto matData = MaterialLoader::loadMaterialData(path);
            if (matData.has_value()) {
                mat->data = matData.value();
                mat->LoadTextures();
                std::cout << "Loaded material: " << path << std::endl;
            }
        }
    }

    // Drag-drop target for materials
    if (ImGui::BeginDragDropTarget()) {
        if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("MATERIAL_ASSET")) {
            std::string path = static_cast<const char*>(payload->Data);
            auto matData = MaterialLoader::loadMaterialData(path);
            if (matData.has_value()) {
                mat->data = matData.value();
                mat->LoadTextures();
                std::cout << "Applied material from drag-drop: " << path << std::endl;
            }
        }
        ImGui::EndDragDropTarget();
    }

    ImGui::Separator();

    // Albedo
    if (ImGui::CollapsingHeader("Albedo", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::ColorEdit4("Color##Albedo", &data.albedoColor[0]);
        drawTextureSlot("Albedo Texture", data.albedoTexture, mat->albedoTexture,
            data.useAlbedoTexture, TextureType::Albedo);
    }

    // Normal
    if (ImGui::CollapsingHeader("Normal")) {
        ImGui::SliderFloat("Strength##Normal", &data.normalStrength, 0.0f, 2.0f);
        drawTextureSlot("Normal Map", data.normalTexture, mat->normalTexture,
            data.useNormalTexture, TextureType::Normal);
    }

    // Metallic/Roughness
    if (ImGui::CollapsingHeader("Metallic & Roughness", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::SliderFloat("Metallic", &data.metallic, 0.0f, 1.0f);
        drawTextureSlot("Metallic Map", data.metallicTexture, mat->metallicTexture,
            data.useMetallicTexture, TextureType::Metallic);

        ImGui::SliderFloat("Roughness", &data.roughness, 0.0f, 1.0f);
        drawTextureSlot("Roughness Map", data.roughnessTexture, mat->roughnessTexture,
            data.useRoughnessTexture, TextureType::Roughness);
    }

    // Ambient Occlusion
    if (ImGui::CollapsingHeader("Ambient Occlusion")) {
        ImGui::SliderFloat("AO##Value", &data.ao, 0.0f, 1.0f);
        drawTextureSlot("AO Map", data.aoTexture, mat->aoTexture,
            data.useAOTexture, TextureType::AO);
    }

    // Emissive
    if (ImGui::CollapsingHeader("Emissive")) {
        ImGui::ColorEdit3("Color##Emissive", &data.emissiveColor[0]);
        ImGui::SliderFloat("Strength##Emissive", &data.emissiveStrength, 0.0f, 10.0f);
        drawTextureSlot("Emissive Map", data.emissiveTexture, mat->emissiveTexture,
            data.useEmissiveTexture, TextureType::Emissive);
    }

    // Additional settings
    if (ImGui::CollapsingHeader("Additional Settings")) {
        ImGui::SliderFloat("Alpha Cutoff", &data.alphaCutoff, 0.0f, 1.0f);
        ImGui::Checkbox("Double Sided", &data.doubleSided);
    }
}

void PropertiesPanel::drawTextureSlot(const char* label, std::string& texturePath,
    std::shared_ptr<Texture>& texture,
    bool& useTexture, TextureType type) {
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
            catch (const std::exception& e) {
                std::cerr << "Failed to load texture: " << e.what() << std::endl;
            }
        }
    }

    ImGui::SameLine();
    if (ImGui::Button("Clear##Texture")) {
        texture.reset();
        texturePath.clear();
        useTexture = false;
    }

    // Drag-drop target
    if (ImGui::BeginDragDropTarget()) {
        if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("TEXTURE_ASSET")) {
            std::string path = static_cast<const char*>(payload->Data);
            try {
                texture = std::make_shared<Texture>(path, type);
                texturePath = path;
                useTexture = true;
                std::cout << "Applied texture from drag-drop: " << path << std::endl;
            }
            catch (const std::exception& e) {
                std::cerr << "Failed to load texture: " << e.what() << std::endl;
            }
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

    if (ImGui::Button("Add Module", ImVec2(-1, 0))) {
        ImGui::OpenPopup("AddModulePopup");
    }

    if (ImGui::BeginPopup("AddModulePopup")) {
        ImGui::SeparatorText("Available Modules");

        for (const auto& moduleOption : m_availableModules) {
            if (!moduleOption.hasFunction(entity)) {
                if (ImGui::MenuItem(moduleOption.name.c_str())) {
                    moduleOption.addFunction(entity);
                }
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
            if (removeFunction) {
                removeFunction();
            }
        }

        ImGui::PopStyleColor(3);
    }

    ImGui::PopStyleVar();
    ImGui::Spacing();
}