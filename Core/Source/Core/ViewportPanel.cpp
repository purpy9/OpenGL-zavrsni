#include "ViewportPanel.h"
#include "Core/Stage.h"
#include "Core/Framebuffer.h"
#include "Core/RenderProcess.h"
#include "Core/GridRenderer.h"
#include "Core/Camera.h"
#include "Core/Shader.h"
#include "Core/AssetManager.h"
#include "Core/TransformModule.h"
#include "Core/RenderModule.h"
#include "Core/Material.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "ImGuizmo.h"
#include <gtc/matrix_transform.hpp>
#include <gtc/type_ptr.hpp>
#include <gtx/matrix_decompose.hpp>
#include <glad/glad.h>
#include <glfw3.h>
#include <filesystem>
#include <algorithm>
#include <iostream>

namespace fs = std::filesystem;

ViewportPanel::ViewportPanel(Stage& stage,
    Framebuffer& viewportFBO,
    RenderProcess& renderProcess,
    GridRenderer& gridRenderer,
    Camera& camera,
    std::shared_ptr<Shader> mainShader,
    AssetManager& assetManager,
    std::vector<EntityID>& selectedEntities,
    EntityID& entityPendingModelLoad,
    Tool& currentTool,
    bool& showGrid,
    float& gridThickness)
    : m_stage(stage)
    , m_viewportFBO(viewportFBO)
    , m_renderProcess(renderProcess)
    , m_gridRenderer(gridRenderer)
    , m_camera(camera)
    , m_mainShader(mainShader)
    , m_assetManager(assetManager)
    , m_selectedEntities(selectedEntities)
    , m_entityPendingModelLoad(entityPendingModelLoad)
    , m_currentTool(currentTool)
    , m_showGrid(showGrid)
    , m_gridThickness(gridThickness) {
}

void ViewportPanel::Draw() {
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::Begin(GetPanelName(), nullptr, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    {
        ImVec2 viewportContentStart = ImGui::GetCursorScreenPos();
        ImVec2 viewportPanelSize = ImGui::GetContentRegionAvail();
        ImVec2 windowPos = ImGui::GetWindowPos();
        ImVec2 viewportMin = ImVec2(windowPos.x, windowPos.y + ImGui::GetFrameHeight());

        bool isViewportFocused = ImGui::IsWindowFocused();
        bool isViewportHovered = ImGui::IsWindowHovered();

        // Gizmo state
        bool isUsingGizmo = ImGuizmo::IsUsing();
        bool isOverGizmo = ImGuizmo::IsOver();

        if (viewportPanelSize.x > 0 && viewportPanelSize.y > 0) {
            // Render scene to framebuffer
            m_viewportFBO.resize((uint32_t)viewportPanelSize.x, (uint32_t)viewportPanelSize.y);
            m_viewportFBO.bind();

            glEnable(GL_DEPTH_TEST);
            glClearColor(0.1f, 0.1f, 0.1f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

            glm::mat4 projM = glm::perspective(glm::radians(60.0f),
                viewportPanelSize.x / viewportPanelSize.y, 0.1f, 100.0f);
            glm::mat4 viewM = m_camera.GetViewMatrix();

            // Render entities
            m_renderProcess.Draw(m_stage, viewM, projM);

            // Render grid
            if (m_showGrid) {
                m_gridThickness = glm::clamp(m_gridThickness, 1.0f, 5.0f);
                glLineWidth(m_gridThickness);
                glm::mat4 viewProjection = projM * viewM;
                m_gridRenderer.draw(viewProjection, m_camera.GetPosition());
            }

            m_viewportFBO.unbind();

            // Display framebuffer texture
            ImGui::Image((void*)(intptr_t)m_viewportFBO.getColorAttachmentID(),
                viewportPanelSize, ImVec2(0, 1), ImVec2(1, 0));

            // Drag and drop target - MUST be immediately after the Image() call
            if (ImGui::BeginDragDropTarget()) {
                if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("ASSET_BROWSER_ITEM")) {
                    std::string assetPath = (const char*)payload->Data;

                    size_t dotPos = assetPath.find_last_of('.');
                    std::string ext;
                    if (dotPos != std::string::npos) {
                        ext = assetPath.substr(dotPos + 1);
                        std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
                    }

                    if (ext == "gltf" || ext == "glb" || ext == "obj" || ext == "fbx") {
                        // Create entity and get its ID
                        EntityID newEntity = m_stage.CreateEntity()->GetId();
                        Entity* entity = m_stage.GetEntity(newEntity);

                        if (entity) {
                            fs::path assetFsPath(assetPath);
                            std::string assetName = assetFsPath.stem().string();
                            entity->SetName(assetName);

                            auto& renderModule = entity->AddModule<RenderModule>();
                            renderModule.material = std::make_shared<Material>();
                            renderModule.material->shader = m_mainShader;

                            m_entityPendingModelLoad = newEntity;
                            m_assetManager.loadAsset(assetPath);

                            m_selectedEntities.clear();
                            m_selectedEntities.push_back(newEntity);

                            std::cout << "Created entity '" << assetName << "' with model from drag-drop" << std::endl;
                        }
                    }
                }
                ImGui::EndDragDropTarget();
            }

            // Process selection box
            processViewportSelection(viewportContentStart, viewportPanelSize, projM, viewM, isOverGizmo);

            // Process gizmo
            processGizmo(viewportContentStart, viewportPanelSize, viewM, projM);

            // Draw toolbar
            drawToolbar(viewportMin);
        }
    }
    ImGui::End();
    ImGui::PopStyleVar();
}

void ViewportPanel::Update(float deltaTime) {
    // Camera updates are now handled in Draw() since they depend on window focus
}

void ViewportPanel::drawToolbar(const ImVec2& viewportTopLeft) {
    ImGui::SetCursorScreenPos(ImVec2(viewportTopLeft.x + 10, viewportTopLeft.y + 10));

    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    ImVec2 controls_start_pos = ImGui::GetCursorScreenPos();
    draw_list->AddRectFilled(controls_start_pos, ImVec2(controls_start_pos.x + 508, controls_start_pos.y + 38),
        IM_COL32(41, 41, 41, 180), 5.0f);

    ImGui::SetCursorScreenPos(ImVec2(viewportTopLeft.x + 15, viewportTopLeft.y + 15));

    toolbarButton("Select (Q)", Tool::Select);
    ImGui::SameLine();
    toolbarButton("Move (W)", Tool::Move);
    ImGui::SameLine();
    toolbarButton("Rotate (E)", Tool::Rotate);
    ImGui::SameLine();
    toolbarButton("Scale (R)", Tool::Scale);
    ImGui::SameLine();

    ImGui::Separator();
    ImGui::SameLine();

    ImGui::Checkbox("Grid", &m_showGrid);
    ImGui::SameLine();
    ImGui::PushItemWidth(100.0f);
    ImGui::SliderFloat("##GridThickness", &m_gridThickness, 1.0f, 5.0f, "%.1f");
    ImGui::PopItemWidth();
}

bool ViewportPanel::toolbarButton(const char* label, Tool buttonTool) {
    bool isSelected = m_currentTool == buttonTool;

    if (isSelected) {
        ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyle().Colors[ImGuiCol_ButtonActive]);
    }

    if (ImGui::Button(label)) {
        m_currentTool = buttonTool;
    }

    if (isSelected) {
        ImGui::PopStyleColor(1);
    }

    return true;
}

void ViewportPanel::processViewportSelection(const ImVec2& viewportContentStart,
    const ImVec2& viewportPanelSize,
    const glm::mat4& projM,
    const glm::mat4& viewM,
    bool isOverGizmo) {
    if (m_currentTool == Tool::Select && ImGui::IsWindowHovered() && !m_camera.IsDragging()) {
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !isOverGizmo) {
            m_selectionStartPos = ImGui::GetMousePos();
            m_isDraggingSelection = true;
        }

        if (m_isDraggingSelection) {
            ImVec2 currentMousePos = ImGui::GetMousePos();
            ImDrawList* draw_list = ImGui::GetWindowDrawList();
            draw_list->AddRect(m_selectionStartPos, currentMousePos,
                IM_COL32(255, 140, 38, 255));
            draw_list->AddRectFilled(m_selectionStartPos, currentMousePos,
                IM_COL32(255, 153, 56, 50));
        }

        if (ImGui::IsMouseReleased(ImGuiMouseButton_Left) && m_isDraggingSelection) {
            m_isDraggingSelection = false;

            if (!ImGui::GetIO().KeyCtrl) {
                m_selectedEntities.clear();
            }

            // Calculate selection rectangle
            ImVec2 mousePos = ImGui::GetMousePos();
            ImVec2 rectMin(ImMin(m_selectionStartPos.x, mousePos.x),
                ImMin(m_selectionStartPos.y, mousePos.y));
            ImVec2 rectMax(ImMax(m_selectionStartPos.x, mousePos.x),
                ImMax(m_selectionStartPos.y, mousePos.y));
            ImRect selectionRect(rectMin, rectMax);

            // Check entities in selection
            const auto& allEntities = m_stage.GetEntities();
            for (auto const& [id, entity] : allEntities) {
                if (auto* transform = entity->GetModule<TransformModule>()) {
                    glm::vec4 posWorld = transform->WorldMatrix * glm::vec4(0.0f, 0.0f, 0.0f, 1.0f);
                    glm::mat4 VP = projM * viewM;
                    glm::vec4 clipSpacePos = VP * posWorld;

                    if (clipSpacePos.w > 0) {
                        glm::vec3 ndcSpacePos = glm::vec3(clipSpacePos) / clipSpacePos.w;
                        ImVec2 screenPos;
                        screenPos.x = viewportContentStart.x +
                            (ndcSpacePos.x + 1.0f) * viewportPanelSize.x / 2.0f;
                        screenPos.y = viewportContentStart.y +
                            (1.0f - ndcSpacePos.y) * viewportPanelSize.y / 2.0f;

                        if (selectionRect.Contains(screenPos)) {
                            if (std::find(m_selectedEntities.begin(), m_selectedEntities.end(), id)
                                == m_selectedEntities.end()) {
                                m_selectedEntities.push_back(id);
                            }
                        }
                    }
                }
            }
        }
    }
    else {
        m_isDraggingSelection = false;
    }
}

void ViewportPanel::processGizmo(const ImVec2& viewportContentStart,
    const ImVec2& viewportPanelSize,
    const glm::mat4& viewM,
    const glm::mat4& projM) {
    if (!m_selectedEntities.empty() && m_currentTool != Tool::Select) {
        ImGuizmo::SetDrawlist(ImGui::GetWindowDrawList());
        ImGuizmo::SetOrthographic(false);
        ImGuizmo::SetRect(viewportContentStart.x, viewportContentStart.y,
            viewportPanelSize.x, viewportPanelSize.y);

        Entity* entity = m_stage.GetEntity(m_selectedEntities.back());
        if (entity) {
            auto transform = entity->GetModule<TransformModule>();
            glm::mat4 entityMatrix = transform->WorldMatrix;

            ImGuizmo::OPERATION operation;
            switch (m_currentTool) {
            case Tool::Move:   operation = ImGuizmo::TRANSLATE; break;
            case Tool::Rotate: operation = ImGuizmo::ROTATE; break;
            case Tool::Scale:  operation = ImGuizmo::SCALE; break;
            default:          operation = ImGuizmo::TRANSLATE; break;
            }

            ImGuizmo::Manipulate(glm::value_ptr(viewM),
                glm::value_ptr(projM),
                operation, ImGuizmo::WORLD,
                glm::value_ptr(entityMatrix));

            if (ImGuizmo::IsUsing()) {
                // Calculate parent world matrix
                glm::mat4 parentWorldMatrix = glm::mat4(1.0f);
                Entity* parent = m_stage.GetEntity(transform->Parent);
                if (parent) {
                    if (auto parentTransform = parent->GetModule<TransformModule>()) {
                        parentWorldMatrix = parentTransform->WorldMatrix;
                    }
                }

                // Calculate new local transform
                glm::mat4 newLocalMatrix = glm::inverse(parentWorldMatrix) * entityMatrix;

                // Decompose and apply
                glm::vec3 scale, position, skew;
                glm::quat rotation;
                glm::vec4 perspective;
                glm::decompose(newLocalMatrix, scale, rotation, position, skew, perspective);

                transform->Position = position;
                transform->Rotation = rotation;
                transform->Scale = scale;
            }
        }
    }
}