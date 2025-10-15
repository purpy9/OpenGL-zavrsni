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

                // Only sync name buffer when switching to a different entity
                if (m_lastSelectedEntity != m_selectedEntities.back()) {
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
                    if (ImGui::CollapsingHeader("Transform Module", ImGuiTreeNodeFlags_DefaultOpen)) {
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
                    if (ImGui::CollapsingHeader("Render Module", ImGuiTreeNodeFlags_DefaultOpen)) {
                        ImGui::Checkbox("Visible", &renderModule->visible);

                        const char* modelName = renderModule->model ? "Model Loaded" : "None";
                        ImGui::Text("Model: %s", modelName);

                        if (ImGui::Button("Load Model...")) {
                            std::string path;
                            if (FileDialog::getPath(path)) {
                                m_entityPendingModelLoad = entity->GetId();
                                m_assetManager.loadAsset(path);
                            }
                        }

                        if (renderModule->material) {
                            ImGui::ColorEdit4("Color Tint", &renderModule->material->colorTint[0]);
                        }
                    }
                }

                ImGui::Separator();

                // Add module button
                if (!entity->HasModule<RenderModule>()) {
                    if (ImGui::Button("Add Render Module")) {
                        auto& render = entity->AddModule<RenderModule>();
                        render.material = std::make_shared<Material>();
                        render.material->shader = m_mainShader;
                    }
                }
            }
        }
        else {
            ImGui::Text("No entity selected.");
            m_lastSelectedEntity = INVALID_ENTITY_ID;
        }
    }
    ImGui::End();
}

void PropertiesPanel::updateEntityNameBuffer(Entity* entity) {
    if (!entity) return;
    strncpy(m_entityNameBuffer, entity->GetName().c_str(), sizeof(m_entityNameBuffer) - 1);
    m_entityNameBuffer[sizeof(m_entityNameBuffer) - 1] = '\0';
}