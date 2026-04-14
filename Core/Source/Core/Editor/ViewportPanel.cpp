#include "ViewportPanel.h"
#include "EditorCamera.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "ImGuizmo.h"

#include "../Assets/AssetManager.h"
#include "../Assets/MaterialLoader.h"
#include "../ECS/Stage.h"
#include "../ECS/Entity.h"
#include "../ECS/LightModule.h"
#include "../ECS/RenderModule.h"
#include "../ECS/TransformModule.h"
#include "../Engine/Logger.h"
#include "../Graphics/Framebuffer.h"
#include "../Graphics/GridRenderer.h"
#include "../Graphics/Shader.h"
#include "../Graphics/Material.h"
#include "../System/RenderProcess.h"
#include "../System/PhysicsProcess.h"

#include <glad/glad.h>
#include <glfw3.h>
#include <gtc/matrix_transform.hpp>
#include <gtc/type_ptr.hpp>
#include <gtc/quaternion.hpp>
#include <gtc/constants.hpp>
#include <gtx/matrix_decompose.hpp>
#include <gtx/quaternion.hpp>
#include <algorithm>
#include <cfloat>
#include <filesystem>
#include <unordered_map>
#include <unordered_set>

namespace fs = std::filesystem;

ViewportPanel::ViewportPanel(Stage& stage,
    Framebuffer& viewportFBO,
    RenderProcess& renderProcess,
    PhysicsProcess& physicsProcess,
    GridRenderer& gridRenderer,
    EditorCamera& camera,
    std::shared_ptr<Shader> mainShader,
    std::shared_ptr<Shader> solidColorShader,
    std::shared_ptr<Shader> outlineShader,
    std::shared_ptr<Shader> pickingShader,
    AssetManager& assetManager,
    std::vector<EntityID>& selectedEntities,
    EntityID& entityPendingModelLoad,
    Tool& currentTool,
    bool& showGrid,
    float& gridThickness,
    ProjectSettings& projectSettings,
    CommandHistory& commandHistory)
    : m_stage(stage)
    , m_viewportFBO(viewportFBO)
    , m_renderProcess(renderProcess)
    , m_physicsProcess(physicsProcess)
    , m_gridRenderer(gridRenderer)
    , m_camera(camera)
    , m_mainShader(mainShader)
    , m_solidColorShader(solidColorShader)
    , m_outlineShader(outlineShader)
    , m_pickingShader(pickingShader)
    , m_assetManager(assetManager)
    , m_selectedEntities(selectedEntities)
    , m_entityPendingModelLoad(entityPendingModelLoad)
    , m_currentTool(currentTool)
    , m_showGrid(showGrid)
    , m_gridThickness(gridThickness)
    , m_projectSettings(projectSettings)
    , m_pickingFBO(1, 1) 
    , m_commandHistory(commandHistory) {
}

void ViewportPanel::Draw() {
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::Begin(GetPanelName(), nullptr, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    {
        // THE FIX: Calculate the EXACT boundaries of the rendered image, ignoring ImGui window tabs
        auto viewportMinRegion = ImGui::GetWindowContentRegionMin();
        auto viewportMaxRegion = ImGui::GetWindowContentRegionMax();
        auto viewportOffset = ImGui::GetWindowPos();

        ImVec2 viewportBounds[2] = {
            { viewportMinRegion.x + viewportOffset.x, viewportMinRegion.y + viewportOffset.y },
            { viewportMaxRegion.x + viewportOffset.x, viewportMaxRegion.y + viewportOffset.y }
        };

        ImVec2 viewportPanelSize = {
            viewportBounds[1].x - viewportBounds[0].x,
            viewportBounds[1].y - viewportBounds[0].y
        };

        // Calculate exact Mouse X/Y relative to the image right now
        ImVec2 mousePos = ImGui::GetMousePos();
        int mouseX = (int)(mousePos.x - viewportBounds[0].x);
        int mouseY = (int)(mousePos.y - viewportBounds[0].y);
        int glMouseY = (int)viewportPanelSize.y - mouseY - 1; // Flipped for OpenGL

        bool isViewportFocused = ImGui::IsWindowFocused();
        m_isHovered = ImGui::IsWindowHovered();

        // Gizmo state
        bool isUsingGizmo = ImGuizmo::IsUsing();
        bool isOverGizmo = ImGuizmo::IsOver();

        if (viewportPanelSize.x > 0 && viewportPanelSize.y > 0) {
            // Render scene to framebuffer
            m_viewportFBO.resize((uint32_t)viewportPanelSize.x, (uint32_t)viewportPanelSize.y);
            m_viewportFBO.bind();

            // =======================================================
            // THE FIX: SHIELD THE 3D ENGINE FROM IMGUI'S 2D STATE!
            // =======================================================
            glEnable(GL_DEPTH_TEST);
            glDepthMask(GL_TRUE);    // Force depth writing ON (ImGui turns this off!)
            glDepthFunc(GL_LEQUAL);

            glDisable(GL_BLEND);     // Force blending OFF (ImGui turns this on!)

            glEnable(GL_CULL_FACE);  // Turn on Backface Culling (Hides the inside of objects)
            glCullFace(GL_BACK);
            // =======================================================

            glClearColor(0.1f, 0.1f, 0.1f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);

            glm::mat4 projM = glm::perspective(glm::radians(60.0f),
                viewportPanelSize.x / viewportPanelSize.y, 0.1f, 100.0f);
            glm::mat4 viewM = m_camera.GetViewMatrix();

            // Render entities
            m_renderProcess.Draw(m_stage, viewM, projM, m_camera.GetPosition(), m_projectSettings.graphics);

            if (Mango::DebugRenderer* debugRenderer = m_physicsProcess.GetDebugRenderer())
                m_renderProcess.DrawDebugGraphics(viewM, projM, m_physicsProcess.GetDebugRenderer());

            // ==========================================
            // AAA POST-PROCESS MERGED OUTLINE PASS
            // ==========================================
            if (!m_selectedEntities.empty()) {
                // PASS 1: Render selected objects as pure white blobs into the hidden Mask FBO
                m_selectionMaskFBO.resize((uint32_t)viewportPanelSize.x, (uint32_t)viewportPanelSize.y);
                m_selectionMaskFBO.bind();

                glClearColor(0.0f, 0.0f, 0.0f, 0.0f); // Clear to black
                glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
                glEnable(GL_DEPTH_TEST);

                m_solidColorShader->Use();
                for (EntityID id : m_selectedEntities) {
                    Entity* entity = m_stage.GetEntity(id);
                    if (!entity) continue;
                    if (auto render = entity->GetModule<RenderModule>(); render && render->model && render->visible) {
                        auto transform = entity->GetModule<TransformModule>();
                        glm::mat4 mvp = projM * viewM * transform->WorldMatrix;
                        m_solidColorShader->SetMat4("uMVP", mvp);
                        render->model->Draw(*m_solidColorShader);
                    }
                }
                m_selectionMaskFBO.unbind();

                // PASS 2: Composite the outline onto the main Viewport FBO
                m_viewportFBO.bind();      // Re-bind the main camera screen
                glDisable(GL_DEPTH_TEST);  // Outline draws ON TOP of everything (X-Ray vision!)

                m_outlineShader->Use();
                m_outlineShader->SetVec3("u_OutlineColor", glm::vec3(1.0f, 0.55f, 0.0f)); // Classic Engine Orange
                m_outlineShader->SetVec2("u_TexelSize", glm::vec2(1.0f / viewportPanelSize.x, 1.0f / viewportPanelSize.y));

                // Bind the white mask texture we just drew
                glActiveTexture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_2D, m_selectionMaskFBO.getColorAttachmentID());
                m_outlineShader->SetInt("u_SelectionMask", 0);

                // Draw the Fullscreen Quad (using the empty VAO trick!)
                static GLuint emptyVAO = 0;
                if (emptyVAO == 0) glGenVertexArrays(1, &emptyVAO);
                glBindVertexArray(emptyVAO);
                glDrawArrays(GL_TRIANGLES, 0, 6);
                glBindVertexArray(0);

                glEnable(GL_DEPTH_TEST); // Reset for the next frame
            }
            // ==========================================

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

            // =======================================================
            // NEW: DRAG AND DROP MATERIAL DIRECTLY ONTO 3D OBJECTS!
            // =======================================================
            if (ImGui::BeginDragDropTarget()) {
                if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("MATERIAL_ASSET")) {
                    std::string matPath = (const char*)payload->Data;

                    ImVec2 mousePos = ImGui::GetMousePos();
                    int mouseX = (int)(mousePos.x - viewportBounds[0].x);
                    int mouseY = (int)(mousePos.y - viewportBounds[0].y);
                    int glMouseY = (int)viewportPanelSize.y - mouseY - 1; // OpenGL flips Y!

                    // THE FIX: Call pickEntityGPU! It automatically renders a fresh picking frame!
                    EntityID droppedOnID = pickEntityGPU(mouseX, glMouseY, (int)viewportPanelSize.x, (int)viewportPanelSize.y, projM, viewM);

                    // If we dropped it on a valid entity...
                    if (droppedOnID != INVALID_ENTITY_ID) {
                        Entity* targetEnt = m_stage.GetEntity(droppedOnID);

                        // Assign the material!
                        if (targetEnt && targetEnt->HasModule<RenderModule>()) {
                            auto* render = targetEnt->GetModule<RenderModule>();
                            render->materialPath = matPath;

                            auto matData = MaterialLoader::loadMaterialData(matPath);
                            if (matData.has_value()) {
                                render->material = std::make_shared<Material>();
                                render->material->shader = m_mainShader;
                                render->material->data = matData.value();
                                render->material->LoadTextures();
                            }
                        }
                    }
                }
                ImGui::EndDragDropTarget();
            }

            // Drag and drop target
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
                        EntityID newEntity = m_stage.CreateEntity()->GetId();
                        Entity* entity = m_stage.GetEntity(newEntity);

                        if (entity) {
                            fs::path assetFsPath(assetPath);
                            std::string assetName = assetFsPath.stem().string();
                            entity->SetName(assetName);

                            auto& renderModule = entity->AddModule<RenderModule>();
                            renderModule.material = std::make_shared<Material>();
                            renderModule.material->shader = m_mainShader;
                            renderModule.material->data.albedoColor = glm::vec4(1.0f, 1.0f, 1.0f, 1.0f);

                            m_entityPendingModelLoad = newEntity;
                            m_assetManager.loadAsset(assetPath);

                            m_selectedEntities.clear();
                            m_selectedEntities.push_back(newEntity);

                            MANGO_CORE_INFO << "Created entity '" << assetName << "' with model from drag-drop" << "\n";
                        }
                    }
                }
                ImGui::EndDragDropTarget();
            }

            // Process selection (works with any tool)
            processViewportSelection(viewportBounds[0], viewportPanelSize, projM, viewM, isOverGizmo, mouseX, glMouseY);

            // Process gizmo (only when entities are selected)
            processGizmo(viewportBounds[0], viewportPanelSize, viewM, projM);

            // Draw toolbar
            drawToolbar(viewportBounds[0]);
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
    draw_list->AddRectFilled(controls_start_pos, ImVec2(controls_start_pos.x + 530, controls_start_pos.y + 38),
        IM_COL32(41, 41, 41, 180), 5.0f);

    ImGui::SetCursorScreenPos(ImVec2(viewportTopLeft.x + 15, viewportTopLeft.y + 15));

    toolbarButton("Move (A)", Tool::Move);
    ImGui::SameLine();
    toolbarButton("Rotate (S)", Tool::Rotate);
    ImGui::SameLine();
    toolbarButton("Scale (D)", Tool::Scale);
    ImGui::SameLine();

    ImGui::Separator();
    ImGui::SameLine();

    // Toggle between Center and Pivot mode
    if (ImGui::Button(m_pivotMode == PivotMode::Center ? "Mode: Center" : "Mode: Pivot")) {
        m_pivotMode = (m_pivotMode == PivotMode::Center) ? PivotMode::Pivot : PivotMode::Center;
    }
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
    bool isOverGizmo,
    int mouseX,
    int glMouseY) {

    // 1. START the selection (Only valid if we are hovering the window and not using Gizmos/Camera)
    if (ImGui::IsWindowHovered() && !m_camera.IsDragging() && !isOverGizmo) {
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            m_selectionStartPos = ImGui::GetMousePos();
            m_isDraggingSelection = true;
        }
    }

    // 2. UPDATE AND END the selection (We do this REGARDLESS of hover state so the box doesn't vanish!)
    if (m_isDraggingSelection) {
        ImVec2 currentMousePos = ImGui::GetMousePos();
        ImDrawList* draw_list = ImGui::GetWindowDrawList();

        draw_list->AddRect(m_selectionStartPos, currentMousePos, IM_COL32(255, 140, 38, 255));
        draw_list->AddRectFilled(m_selectionStartPos, currentMousePos, IM_COL32(255, 153, 56, 50));

        if (ImGui::IsMouseReleased(ImGuiMouseButton_Left)) {
            m_isDraggingSelection = false;

            // Calculate distance between start and end position
            float dragDistance = sqrt(pow(currentMousePos.x - m_selectionStartPos.x, 2) +
                pow(currentMousePos.y - m_selectionStartPos.y, 2));

            // THE FIX: Increased from 5.0f to 15.0f to absorb mouse click micro-jitters!
            if (dragDistance < 15.0f) {
                // THE FIX: Pass the exact pre-calculated integers!
                EntityID clickedEntity = pickEntityGPU(mouseX, glMouseY, (int)viewportPanelSize.x, (int)viewportPanelSize.y, projM, viewM);

                if (clickedEntity != INVALID_ENTITY_ID) {
                    if (ImGui::GetIO().KeyCtrl) {
                        auto it = std::find(m_selectedEntities.begin(), m_selectedEntities.end(), clickedEntity);
                        if (it != m_selectedEntities.end()) m_selectedEntities.erase(it);
                        else m_selectedEntities.push_back(clickedEntity);
                    }
                    else {
                        m_selectedEntities.clear();
                        m_selectedEntities.push_back(clickedEntity);
                    }
                }
                else if (!ImGui::GetIO().KeyCtrl) {
                    m_selectedEntities.clear();
                }
            }
            else {
                // Box selection
                std::unordered_set<EntityID> entitiesInBox = pickEntitiesInBoxGPU(
                    m_selectionStartPos, currentMousePos, viewportContentStart,
                    viewportPanelSize, projM, viewM);

                if (!ImGui::GetIO().KeyCtrl) {
                    m_selectedEntities.clear();
                }

                for (EntityID id : entitiesInBox) {
                    if (std::find(m_selectedEntities.begin(), m_selectedEntities.end(), id) == m_selectedEntities.end()) {
                        m_selectedEntities.push_back(id);
                    }
                }
            }
        }
    }

    // Edge case safety net
    if (ImGuizmo::IsUsing()) {
        m_isDraggingSelection = false;
    }
}

// GPU COLOR PICKING - Single pixel
EntityID ViewportPanel::pickEntityGPU(int mouseX, int glMouseY, int viewportWidth, int viewportHeight,
    const glm::mat4& projM, const glm::mat4& viewM) {

    // Safety check: Don't read if mouse is outside the rendered image!
    if (mouseX < 0 || glMouseY < 0 || mouseX >= viewportWidth || glMouseY >= viewportHeight) {
        return INVALID_ENTITY_ID;
    }

    m_pickingFBO.resize((uint32_t)viewportWidth, (uint32_t)viewportHeight);
    m_pickingFBO.bind();

    glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);

    m_pickingShader->Use();

    uint32_t entityIndex = 1;
    std::unordered_map<uint32_t, EntityID> colorToEntity;

    for (auto& [id, entity] : m_stage.GetEntities()) {
        auto* renderModule = entity->GetModule<RenderModule>();
        auto* transformModule = entity->GetModule<TransformModule>();

        // Only draw visible objects to the picking buffer
        if (renderModule && renderModule->model && transformModule && renderModule->visible) {
            float r = ((entityIndex >> 0) & 0xFF) / 255.0f;
            float g = ((entityIndex >> 8) & 0xFF) / 255.0f;
            float b = ((entityIndex >> 16) & 0xFF) / 255.0f;

            colorToEntity[entityIndex] = id;

            glm::mat4 mvp = projM * viewM * transformModule->WorldMatrix;
            m_pickingShader->SetMat4("uMVP", mvp);
            m_pickingShader->SetVec4("uPickingColor", glm::vec4(r, g, b, 1.0f));

            renderModule->model->Draw(*m_pickingShader);
            entityIndex++;
        }
    }

    // Read the exact single pixel
    unsigned char pixel[4];
    glReadPixels(mouseX, glMouseY, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);

    m_pickingFBO.unbind();

    uint32_t pickedIndex = pixel[0] + (pixel[1] << 8) + (pixel[2] << 16);

    if (pickedIndex > 0 && colorToEntity.find(pickedIndex) != colorToEntity.end()) {
        return colorToEntity[pickedIndex];
    }

    return INVALID_ENTITY_ID;
}
// GPU COLOR PICKING - Box selection
std::unordered_set<EntityID> ViewportPanel::pickEntitiesInBoxGPU(
    const ImVec2& startPos, const ImVec2& endPos,
    const ImVec2& viewportContentStart, const ImVec2& viewportPanelSize,
    const glm::mat4& projM, const glm::mat4& viewM) {

    std::unordered_set<EntityID> selectedEntities;

    // Render scene with unique colors
    m_pickingFBO.resize((uint32_t)viewportPanelSize.x, (uint32_t)viewportPanelSize.y);
    m_pickingFBO.bind();

    glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);

    m_pickingShader->Use();

    uint32_t entityIndex = 1;
    std::unordered_map<uint32_t, EntityID> colorToEntity;

    for (auto& [id, entity] : m_stage.GetEntities()) {
        auto* renderModule = entity->GetModule<RenderModule>();
        auto* transformModule = entity->GetModule<TransformModule>();

        if (renderModule && renderModule->model && transformModule && renderModule->visible) {
            float r = ((entityIndex >> 0) & 0xFF) / 255.0f;
            float g = ((entityIndex >> 8) & 0xFF) / 255.0f;
            float b = ((entityIndex >> 16) & 0xFF) / 255.0f;

            colorToEntity[entityIndex] = id;

            glm::mat4 modelMatrix = transformModule->WorldMatrix;
            glm::mat4 mvp = projM * viewM * modelMatrix;

            m_pickingShader->SetMat4("uMVP", mvp);
            m_pickingShader->SetVec4("uPickingColor", glm::vec4(r, g, b, 1.0f));

            renderModule->model->Draw(*m_pickingShader);

            entityIndex++;
        }
    }

    // Calculate selection box in viewport coordinates
    int minX = (int)ImMin(startPos.x - viewportContentStart.x, endPos.x - viewportContentStart.x);
    int maxX = (int)ImMax(startPos.x - viewportContentStart.x, endPos.x - viewportContentStart.x);
    int minY = (int)ImMin(startPos.y - viewportContentStart.y, endPos.y - viewportContentStart.y);
    int maxY = (int)ImMax(startPos.y - viewportContentStart.y, endPos.y - viewportContentStart.y);

    // Clamp to viewport bounds
    minX = glm::clamp(minX, 0, (int)viewportPanelSize.x - 1);
    maxX = glm::clamp(maxX, 0, (int)viewportPanelSize.x - 1);
    minY = glm::clamp(minY, 0, (int)viewportPanelSize.y - 1);
    maxY = glm::clamp(maxY, 0, (int)viewportPanelSize.y - 1);

    int width = maxX - minX + 1;
    int height = maxY - minY + 1;

    if (width <= 0 || height <= 0) {
        m_pickingFBO.unbind();
        return selectedEntities;
    }

    // Read all pixels in the selection box
    std::vector<unsigned char> pixels(width * height * 4);

    // Flip Y coordinates for OpenGL
    int glMinY = (int)viewportPanelSize.y - maxY - 1;
    glReadPixels(minX, glMinY, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());

    m_pickingFBO.unbind();

    // Sample pixels with stride to improve performance for large selections
    int stride = glm::max(1, (int)sqrt(width * height) / 50); // Adaptive sampling

    for (int y = 0; y < height; y += stride) {
        for (int x = 0; x < width; x += stride) {
            int idx = (y * width + x) * 4;

            uint32_t pickedIndex = pixels[idx] + (pixels[idx + 1] << 8) + (pixels[idx + 2] << 16);

            if (pickedIndex > 0 && colorToEntity.find(pickedIndex) != colorToEntity.end()) {
                selectedEntities.insert(colorToEntity[pickedIndex]);
            }
        }
    }

    return selectedEntities;
}

void ViewportPanel::processGizmo(const ImVec2& viewportContentStart,
    const ImVec2& viewportPanelSize,
    const glm::mat4& viewM,
    const glm::mat4& projM) {

    if (m_selectedEntities.empty()) return;

    // We use static variables to "freeze" the Gizmo while the mouse is held down.
    // This COMPLETELY eliminates the glitching/jittering feedback loop.
    static glm::mat4 s_gizmoMatrix = glm::mat4(1.0f);
    static glm::mat4 s_initialGizmoMatrix = glm::mat4(1.0f);

    bool isUsing = ImGuizmo::IsUsing();

    // 1. Only rebuild the Gizmo's origin when we are NOT dragging it!
    if (!isUsing) {
        glm::vec3 gizmoOrigin(0.0f);
        Entity* primaryEntity = m_stage.GetEntity(m_selectedEntities.back()); // Last selected is "Primary"
        auto primaryTransform = primaryEntity->GetModule<TransformModule>();

        if (m_pivotMode == PivotMode::Center) {
            for (EntityID id : m_selectedEntities) {
                Entity* e = m_stage.GetEntity(id);
                gizmoOrigin += e->GetModule<TransformModule>()->GetPosition();
            }
            gizmoOrigin /= (float)m_selectedEntities.size();
        }
        else {
            gizmoOrigin = primaryTransform->GetPosition();
        }

        glm::quat gizmoRotation = primaryTransform->GetRotation();
        s_gizmoMatrix = glm::translate(glm::mat4(1.0f), gizmoOrigin) * glm::mat4_cast(gizmoRotation);
    }

    // Setup ImGuizmo Window
    ImGuizmo::SetDrawlist(ImGui::GetWindowDrawList());
    ImGuizmo::SetOrthographic(false);
    ImGuizmo::SetRect(viewportContentStart.x, viewportContentStart.y, viewportPanelSize.x, viewportPanelSize.y);

    ImGuizmo::OPERATION operation;
    switch (m_currentTool) {
    case Tool::Move:   operation = ImGuizmo::TRANSLATE; break;
    case Tool::Rotate: operation = ImGuizmo::ROTATE; break;
    case Tool::Scale:  operation = ImGuizmo::SCALE; break;
    default:           operation = ImGuizmo::TRANSLATE; break;
    }

    // Draw and Interact with the Gizmo
    ImGuizmo::Manipulate(glm::value_ptr(viewM), glm::value_ptr(projM), operation, ImGuizmo::WORLD, glm::value_ptr(s_gizmoMatrix));

    // Update our flag AFTER manipulate
    isUsing = ImGuizmo::IsUsing();

    // 3. Capture the baseline matrices the exact moment the user clicks the mouse
    if (isUsing && !m_wasUsingGizmo) {
        s_initialGizmoMatrix = s_gizmoMatrix; // Freeze the start delta
        m_initialWorldMatrices.clear();
        m_initialTransforms.clear(); // <-- Clear our new map

        // Capture Undo state for ALL selected entities!
        for (EntityID id : m_selectedEntities) {
            Entity* entity = m_stage.GetEntity(id);
            auto pt = entity->GetModule<TransformModule>();

            m_initialWorldMatrices[id] = pt->WorldMatrix;
            m_initialTransforms[id] = { pt->GetPosition(), pt->GetRotation(), pt->GetScale() };
        }
    }

    // 4. Apply YOUR Custom Math!
    if (isUsing) {
        // Calculate difference between the frozen start frame and right now
        glm::mat4 deltaMatrix = s_gizmoMatrix * glm::inverse(s_initialGizmoMatrix);

        for (EntityID id : m_selectedEntities) {
            Entity* entity = m_stage.GetEntity(id);
            auto transform = entity->GetModule<TransformModule>();

            glm::mat4 newWorldMatrix;

            if (m_pivotMode == PivotMode::Center || m_currentTool == Tool::Move) {
                // CENTER MODE: Orbits objects around the center and scales relative to the center!
                newWorldMatrix = deltaMatrix * m_initialWorldMatrices[id];
            }
            else {
                // PIVOT MODE (Rotate/Scale): Objects modify themselves in place!
                float dT[3], dR[3], dS[3], oT[3], oR[3], oS[3];
                ImGuizmo::DecomposeMatrixToComponents(glm::value_ptr(s_gizmoMatrix), dT, dR, dS);
                ImGuizmo::DecomposeMatrixToComponents(glm::value_ptr(s_initialGizmoMatrix), oT, oR, oS);

                glm::vec3 deltaRot = glm::vec3(dR[0] - oR[0], dR[1] - oR[1], dR[2] - oR[2]);
                glm::vec3 deltaScale = glm::vec3(dS[0] / oS[0], dS[1] / oS[1], dS[2] / oS[2]);

                newWorldMatrix = m_initialWorldMatrices[id];
                if (m_currentTool == Tool::Rotate) {
                    newWorldMatrix = newWorldMatrix * glm::mat4_cast(glm::quat(glm::radians(deltaRot)));
                }
                else if (m_currentTool == Tool::Scale) {
                    newWorldMatrix = glm::scale(newWorldMatrix, deltaScale);
                }
            }

            // 5. Decompose the final World Matrix back into Local Space 
            glm::mat4 parentWorldMatrix = glm::mat4(1.0f);
            Entity* parent = m_stage.GetEntity(transform->Parent);
            if (parent && parent->HasModule<TransformModule>()) {
                parentWorldMatrix = parent->GetModule<TransformModule>()->WorldMatrix;
            }

            glm::mat4 newLocalMatrix = glm::inverse(parentWorldMatrix) * newWorldMatrix;

            // USE GLM DECOMPOSE INSTEAD OF IMGUIZMO (Prevents Euler Gymbal Lock Flipping!)
            glm::vec3 lPos, lScale, lSkew;
            glm::vec4 lPersp;
            glm::quat lRot;
            glm::decompose(newLocalMatrix, lScale, lRot, lPos, lSkew, lPersp);

            transform->SetPosition(lPos);
            transform->SetRotation(lRot);
            transform->SetScale(lScale);
        }
    }

    // 6. Mouse wrapping & Undo/Redo Dispatch
    GLFWwindow* window = (GLFWwindow*)ImGui::GetIO().BackendPlatformUserData;
    if (isUsing && !m_wasUsingGizmo) {
        if (glfwRawMouseMotionSupported()) glfwSetInputMode(window, GLFW_RAW_MOUSE_MOTION, GLFW_TRUE);
    }

    if (!isUsing && m_wasUsingGizmo) {
        glfwSetInputMode(window, GLFW_RAW_MOUSE_MOTION, GLFW_FALSE);

        // TRIGGER UNDO/REDO ON MOUSE RELEASE
        std::vector<TransformCommand::TransformChange> changes;
        for (EntityID id : m_selectedEntities) {
            Entity* entity = m_stage.GetEntity(id);
            if (!entity) continue;
            auto pt = entity->GetModule<TransformModule>();

            TransformCommand::TransformData finalData = { pt->GetPosition(), pt->GetRotation(), pt->GetScale() };
            changes.push_back({ id, m_initialTransforms[id], finalData });
        }

        if (!changes.empty()) {
            m_commandHistory.ExecuteCommand(std::make_unique<TransformCommand>(m_stage, changes));
        }
    }

    m_wasUsingGizmo = isUsing;
}