#include "PropertiesPanel.h"
#include "Core/Stage.h"
#include "Core/Shader.h"
#include "Core/RenderModule.h"
#include "Core/TransformProcess.h"
#include "Core/Material.h"
#include "Core/FileDialog.h"
#include "Core/AssetManager.h"
#include "imgui.h"
#include <glm.hpp>
#include <gtc/quaternion.hpp>
#include <gtc/type_ptr.hpp>
#include <cstring>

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
        false // Cannot be removed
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
        true // Can be removed
        });

    // Add more modules here as you create them:
    // m_availableModules.push_back({
    //     "Physics Module",
    //     [](Entity* entity) { entity->AddModule<PhysicsModule>(); },
    //     [](Entity* entity) { return entity->HasModule<PhysicsModule>(); },
    //     [](Entity* entity) { entity->RemoveModule<PhysicsModule>(); },
    //     true
    // });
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

                // Sync name buffer when switching to a different entity OR when the name has changed
                if (m_lastSelectedEntity != m_selectedEntities.back() ||
                    entity->GetName() != std::string(m_entityNameBuffer)) {
                    updateEntityNameBuffer(entity);
                    m_lastSelectedEntity = m_selectedEntities.back();
                }

                // Editable name field
                ImGui::AlignTextToFramePadding();
                ImGui::Text("Name:");
                ImGui::SameLine();

                ImGui::PushItemWidth(-1);
                if (ImGui::InputText("##EntityName", m_entityNameBuffer, sizeof(m_entityNameBuffer),
                    ImGuiInputTextFlags_EnterReturnsTrue)) {
                    entity->SetName(std::string(m_entityNameBuffer));
                }

                // Also update on focus lost
                if (ImGui::IsItemDeactivatedAfterEdit()) {
                    entity->SetName(std::string(m_entityNameBuffer));
                }

                ImGui::PopItemWidth();

                ImGui::Separator();

                // Transform Module
                if (auto transformModule = entity->GetModule<TransformModule>()) {
                    drawModuleHeader(entity, "Transform Module", false, nullptr);
                    if (ImGui::CollapsingHeader("##TransformModule", ImGuiTreeNodeFlags_DefaultOpen)) {
                        ImGui::DragFloat3("Position", &transformModule->Position.x, 0.1f);

                        glm::vec3 eulerAngles = glm::degrees(glm::eulerAngles(transformModule->Rotation));
                        if (ImGui::DragFloat3("Rotation", &eulerAngles.x, 1.0f)) {
                            transformModule->Rotation = glm::quat(glm::radians(eulerAngles));
                        }

                        ImGui::DragFloat3("Scale", &transformModule->Scale.x, 0.1f);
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

                            const char* modelName = renderModule->model ? "Model Loaded" : "None";
                            ImGui::Text("Model: %s", modelName);

                            if (ImGui::Button("Load Model...")) {
                                std::string path;
                                if (FileDialog::getPath(path)) {
                                    // Check if file is already in assets folder
                                    fs::path selectedPath(path);
                                    fs::path assetsPath("assets");

                                    std::string finalPath = path;

                                    // Check if the file is inside the assets folder
                                    try {
                                        fs::path canonicalSelected = fs::canonical(selectedPath);
                                        fs::path canonicalAssets = fs::canonical(assetsPath);

                                        // Check if selected path starts with assets path
                                        auto selectedStr = canonicalSelected.string();
                                        auto assetsStr = canonicalAssets.string();

                                        bool isInAssets = selectedStr.find(assetsStr) == 0;

                                        // If file is outside assets folder, copy it in
                                        if (!isInAssets) {
                                            fs::path targetPath = assetsPath / selectedPath.filename();

                                            // Only copy if it doesn't already exist
                                            if (!fs::exists(targetPath)) {
                                                fs::create_directories(assetsPath);
                                                fs::copy_file(selectedPath, targetPath, fs::copy_options::overwrite_existing);
                                                std::cout << "Imported asset to: " << targetPath << std::endl;
                                            }
                                            else {
                                                std::cout << "Asset already exists in project: " << targetPath << std::endl;
                                            }
                                            finalPath = targetPath.string();
                                        }
                                    }
                                    catch (const fs::filesystem_error& e) {
                                        std::cerr << "Failed to process asset path: " << e.what() << std::endl;
                                    }

                                    m_entityPendingModelLoad = entity->GetId();
                                    m_assetManager.loadAsset(finalPath);
                                }
                            }

                            if (renderModule->material) {
                                ImGui::ColorEdit4("Color Tint", &renderModule->material->colorTint[0]);
                            }
                        }
                    }

                    // Remove after drawing to avoid accessing deleted memory
                    if (shouldRemove) {
                        entity->RemoveModule<RenderModule>();
                    }
                }

                ImGui::Separator();

                // Add Module dropdown menu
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

void PropertiesPanel::drawAddModuleMenu(Entity* entity) {
    // Check if there are any modules that can be added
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
            // Only show modules that aren't already added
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

    // Calculate button width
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