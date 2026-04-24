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
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::Begin("Game");

    m_isFocused = ImGui::IsWindowFocused();

    // 1. Draw the Aspect Ratio dropdown bar at the top
    const char* aspects[] = { "Free Aspect", "16:9 (FHD/4K)", "21:9 (Ultrawide)", "4:3 (Classic)" };

    ImGui::SetCursorPos(ImVec2(10, 5)); // Slight padding for the combo box
    ImGui::PushItemWidth(150);
    ImGui::Combo("##Aspect", &m_currentAspectIndex, aspects, 4);
    ImGui::PopItemWidth();

    // Move cursor down below the combo box
    ImGui::SetCursorPosY(35.0f);

    // 2. Calculate the available rendering area
    ImVec2 avail = ImGui::GetContentRegionAvail();

    float targetAspect = 0.0f;
    if (m_currentAspectIndex == 1) targetAspect = 16.0f / 9.0f;
    else if (m_currentAspectIndex == 2) targetAspect = 21.0f / 9.0f;
    else if (m_currentAspectIndex == 3) targetAspect = 4.0f / 3.0f;

    ImVec2 renderSize = avail;

    // 3. Letterboxing Logic
    if (targetAspect > 0.0f && avail.y > 0.0f) {
        float windowAspect = avail.x / avail.y;

        if (windowAspect > targetAspect) {
            // Window is too wide -> Pillarbox (bars on left and right)
            renderSize.x = avail.y * targetAspect;
            renderSize.y = avail.y;
        }
        else {
            // Window is too tall -> Letterbox (bars on top and bottom)
            renderSize.x = avail.x;
            renderSize.y = avail.x / targetAspect;
        }
    }

    // 4. Center the image within the available space
    ImVec2 cursorStart = ImGui::GetCursorPos();
    cursorStart.x += (avail.x - renderSize.x) * 0.5f;
    cursorStart.y += (avail.y - renderSize.y) * 0.5f;
    ImGui::SetCursorPos(cursorStart);

    // Render the Framebuffer
    if (m_gameFBO.getColorAttachmentID() != 0) {
        ImGui::Image((void*)(intptr_t)m_gameFBO.getColorAttachmentID(), renderSize, ImVec2(0, 1), ImVec2(1, 0));
    }

    ImGui::End();
    ImGui::PopStyleVar();
}