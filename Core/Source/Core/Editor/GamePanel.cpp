#include "GamePanel.h"
#include "imgui.h"

#include "../Graphics/Framebuffer.h"
#include "../ECS/Stage.h"
#include "../ECS/Entity.h"
#include "../ECS/CameraModule.h"
#include "../ECS/TransformModule.h"
#include "../System/RenderProcess.h"

GamePanel::GamePanel(Stage& stage, Framebuffer& gameFBO, RenderProcess& renderProcess, ProjectSettings& projectSettings)
    : m_stage(stage), m_gameFBO(gameFBO), m_renderProcess(renderProcess), m_projectSettings(projectSettings) {
}

void GamePanel::Draw() {
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::Begin(GetPanelName());

    m_isFocused = ImGui::IsWindowFocused() || ImGui::IsWindowHovered();
    ImVec2 viewportPanelSize = ImGui::GetContentRegionAvail();

    if (viewportPanelSize.x > 0.0f && viewportPanelSize.y > 0.0f) {

        // 1. Resize your FBO using your lowercase method
        m_gameFBO.resize((unsigned int)viewportPanelSize.x, (unsigned int)viewportPanelSize.y);
        m_gameFBO.bind();

        // Protect OpenGL state from ImGui (Just like in ViewportPanel)
        glEnable(GL_DEPTH_TEST);
        glDepthMask(GL_TRUE);
        glDepthFunc(GL_LEQUAL);
        glDisable(GL_BLEND);
        glEnable(GL_CULL_FACE);
        glCullFace(GL_BACK);

        // 2. Find the Primary Camera
        Entity* primaryCameraEntity = nullptr;
        for (auto& [id, entity] : m_stage.GetEntities()) {
            auto* cam = entity->GetModule<CameraModule>();
            if (cam && cam->isPrimary) {
                primaryCameraEntity = entity.get();
                break;
            }
        }

        // 3. Render the Scene
        if (primaryCameraEntity) {
            auto* camModule = primaryCameraEntity->GetModule<CameraModule>();
            auto* transform = primaryCameraEntity->GetModule<TransformModule>();

            float aspect = viewportPanelSize.x / viewportPanelSize.y;

            glClearColor(m_projectSettings.graphics.clearColor.r, m_projectSettings.graphics.clearColor.g, m_projectSettings.graphics.clearColor.b, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);

            m_renderProcess.Draw(
                m_stage,
                camModule->GetViewMatrix(transform->WorldMatrix),
                camModule->GetProjection(aspect),
                transform->GetPosition(),
                m_projectSettings.graphics
            );
        }
        else {
            // If no camera exists, just draw a blank screen
            glClearColor(0.1f, 0.1f, 0.1f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
        }

        m_gameFBO.unbind();

        // 4. Draw the FBO to ImGui
        uint32_t textureID = m_gameFBO.getColorAttachmentID();
        ImGui::Image((void*)(intptr_t)textureID, viewportPanelSize, ImVec2(0, 1), ImVec2(1, 0));
    }

    ImGui::End();
    ImGui::PopStyleVar();
}