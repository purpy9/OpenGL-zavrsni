#include "ViewportPanel.h"
#include "EditorCamera.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "ImGuizmo.h"

#include "../Assets/AssetManager.h"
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
            processViewportSelection(viewportContentStart, viewportPanelSize, projM, viewM, isOverGizmo);

            // Process gizmo (only when entities are selected)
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
    draw_list->AddRectFilled(controls_start_pos, ImVec2(controls_start_pos.x + 428, controls_start_pos.y + 38),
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

    // Selection works regardless of current tool, but not while using gizmo or camera
    if (ImGui::IsWindowHovered() && !m_camera.IsDragging() && !isOverGizmo) {
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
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

            ImVec2 mousePos = ImGui::GetMousePos();

            // Calculate distance between start and end position
            float dragDistance = sqrt(pow(mousePos.x - m_selectionStartPos.x, 2) +
                pow(mousePos.y - m_selectionStartPos.y, 2));

            // If drag distance is very small, treat it as a single click
            if (dragDistance < 5.0f) {
                // Single click selection using GPU picking
                EntityID clickedEntity = pickEntityGPU(mousePos, viewportContentStart,
                    viewportPanelSize, projM, viewM);

                if (clickedEntity != INVALID_ENTITY_ID) {
                    if (ImGui::GetIO().KeyCtrl) {
                        auto it = std::find(m_selectedEntities.begin(), m_selectedEntities.end(), clickedEntity);
                        if (it != m_selectedEntities.end()) {
                            m_selectedEntities.erase(it);
                        }
                        else {
                            m_selectedEntities.push_back(clickedEntity);
                        }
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
                // Box selection using GPU picking
                std::unordered_set<EntityID> entitiesInBox = pickEntitiesInBoxGPU(
                    m_selectionStartPos, mousePos, viewportContentStart,
                    viewportPanelSize, projM, viewM);

                if (!ImGui::GetIO().KeyCtrl) {
                    m_selectedEntities.clear();
                }

                for (EntityID id : entitiesInBox) {
                    if (std::find(m_selectedEntities.begin(), m_selectedEntities.end(), id)
                        == m_selectedEntities.end()) {
                        m_selectedEntities.push_back(id);
                    }
                }
            }
        }
    }
    else if (!ImGuizmo::IsUsing()) {
        m_isDraggingSelection = false;
    }
}

// GPU COLOR PICKING - Single pixel
EntityID ViewportPanel::pickEntityGPU(const ImVec2& mousePos, const ImVec2& viewportContentStart,
    const ImVec2& viewportPanelSize, const glm::mat4& projM,
    const glm::mat4& viewM) {
    // Render scene with unique colors for each entity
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

        if (renderModule && renderModule->model && transformModule) {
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

    // Read pixel at mouse position
    int x = (int)(mousePos.x - viewportContentStart.x);
    int y = (int)(viewportPanelSize.y - (mousePos.y - viewportContentStart.y));

    unsigned char pixel[4];
    glReadPixels(x, y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);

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

        if (renderModule && renderModule->model && transformModule) {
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
    if (!m_selectedEntities.empty()) {
        Entity* entity = m_stage.GetEntity(m_selectedEntities.back());
        if (!entity) return;

        auto transform = entity->GetModule<TransformModule>();
        if (!transform) return;

        ImGuizmo::SetDrawlist(ImGui::GetWindowDrawList());
        ImGuizmo::SetOrthographic(false);
        ImGuizmo::SetRect(viewportContentStart.x, viewportContentStart.y,
            viewportPanelSize.x, viewportPanelSize.y);

        glm::mat4 entityMatrix = transform->WorldMatrix;

        ImGuizmo::OPERATION operation;
        switch (m_currentTool) {
        case Tool::Move:   operation = ImGuizmo::TRANSLATE; break;
        case Tool::Rotate: operation = ImGuizmo::ROTATE; break;
        case Tool::Scale:  operation = ImGuizmo::SCALE; break;
        default:          operation = ImGuizmo::TRANSLATE; break;
        }

        // Use ImGuizmo normally
        ImGuizmo::Manipulate(glm::value_ptr(viewM),
            glm::value_ptr(projM),
            operation, ImGuizmo::WORLD,
            glm::value_ptr(entityMatrix));

        // Handle cursor wrapping to prevent leaving window
        bool isUsing = ImGuizmo::IsUsing();
        GLFWwindow* window = (GLFWwindow*)ImGui::GetIO().BackendPlatformUserData;

        if (isUsing && !m_wasUsingGizmo) {
            // Started using gizmo - enable raw mouse motion for better precision
            m_initialTransformData = { transform->GetPosition(), transform->GetRotation(), transform->GetScale() };

            if (glfwRawMouseMotionSupported())
                glfwSetInputMode(window, GLFW_RAW_MOUSE_MOTION, GLFW_TRUE);
        }

        if (isUsing) {
            // Get current mouse position
            double mouseX, mouseY;
            glfwGetCursorPos(window, &mouseX, &mouseY);

            // Get window size
            int windowWidth, windowHeight;
            glfwGetWindowSize(window, &windowWidth, &windowHeight);

            // Define margins from window edges
            const double margin = 50.0;
            bool needsWrap = false;
            double newX = mouseX;
            double newY = mouseY;

            // Check if cursor is near edges and wrap it
            if (mouseX < margin) {
                newX = windowWidth - margin - 1;
                needsWrap = true;
            }
            else if (mouseX > windowWidth - margin) {
                newX = margin + 1;
                needsWrap = true;
            }

            if (mouseY < margin) {
                newY = windowHeight - margin - 1;
                needsWrap = true;
            }
            else if (mouseY > windowHeight - margin) {
                newY = margin + 1;
                needsWrap = true;
            }

            // Wrap cursor position
            if (needsWrap) {
                glfwSetCursorPos(window, newX, newY);
            }
        }

        if (!isUsing && m_wasUsingGizmo) {
            glfwSetInputMode(window, GLFW_RAW_MOUSE_MOTION, GLFW_FALSE);

            TransformCommand::TransformData newData = { transform->GetPosition(), transform->GetRotation(), transform->GetScale() };

            // Only push if it actually moved!
            if (glm::distance(m_initialTransformData.position, newData.position) > 0.001f ||
                glm::distance(m_initialTransformData.scale, newData.scale) > 0.001f ||
                glm::dot(m_initialTransformData.rotation, newData.rotation) < 0.999f) {

                m_commandHistory.ExecuteCommand(std::make_unique<TransformCommand>(
                    m_stage, m_selectedEntities[0], m_initialTransformData, newData
                ));
            }
        }

        m_wasUsingGizmo = isUsing;

        // Apply transformation if gizmo was manipulated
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

            float matrixTranslation[3], matrixRotation[3], matrixScale[3];
            ImGuizmo::DecomposeMatrixToComponents(glm::value_ptr(newLocalMatrix), matrixTranslation, matrixRotation, matrixScale);

            transform->SetPosition(glm::vec3(matrixTranslation[0], matrixTranslation[1], matrixTranslation[2]));

            glm::vec3 eulerRotDeg = glm::vec3(matrixRotation[0], matrixRotation[1], matrixRotation[2]);
            transform->SetRotation(glm::quat(glm::radians(eulerRotDeg)));

            transform->SetScale(glm::vec3(matrixScale[0], matrixScale[1], matrixScale[2]));
        }
    }
}