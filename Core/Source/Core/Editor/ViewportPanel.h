#ifndef VIEWPORTPANEL_H
#define VIEWPORTPANEL_H

#include "Panel.h"
#include "imgui.h"

#include "../Commands/CommandHistory.h"
#include "../Commands/TransformCommand.h"
#include "../Graphics/Framebuffer.h"
#include "../Engine/ProjectSettings.h"
#include "../Engine/Types.h"

#include <glm.hpp>
#include <gtc/quaternion.hpp>
#include <vector>
#include <memory>
#include <unordered_set>

class Stage;
class Entity;
class Framebuffer;
class RenderProcess;
class PhysicsProcess;
class GridRenderer;
class EditorCamera;
class Shader;
class AssetManager;

enum class Tool { Move, Rotate, Scale };
enum class PivotMode { Center, Pivot };

class ViewportPanel : public Panel {
public:
    ViewportPanel(Stage& stage,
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
        CommandHistory& commandHistory);

    ~ViewportPanel() = default;

    void Draw() override;
    void Update(float deltaTime);
    const char* GetPanelName() const override { return "3D Viewport"; }

    bool IsHovered() const { return m_isHovered; }

private:
    Stage& m_stage;
    Framebuffer& m_viewportFBO;
    RenderProcess& m_renderProcess;
    PhysicsProcess& m_physicsProcess;
    GridRenderer& m_gridRenderer;
    EditorCamera& m_camera;
    std::shared_ptr<Shader> m_mainShader;
    std::shared_ptr<Shader> m_solidColorShader;
    std::shared_ptr<Shader> m_outlineShader;
    std::shared_ptr<Shader> m_pickingShader;
    AssetManager& m_assetManager;
    std::vector<EntityID>& m_selectedEntities;
    std::unordered_map<EntityID, glm::mat4> m_initialWorldMatrices;
    EntityID& m_entityPendingModelLoad;
    Tool& m_currentTool;
    PivotMode m_pivotMode = PivotMode::Center;
    bool& m_showGrid;
    float& m_gridThickness;
    ProjectSettings& m_projectSettings;
    CommandHistory& m_commandHistory;
    std::unordered_map<EntityID, TransformCommand::TransformData> m_initialTransforms;

    bool m_isDraggingSelection = false;
    ImVec2 m_selectionStartPos;
    Framebuffer m_pickingFBO{ 1, 1 };
    Framebuffer m_selectionMaskFBO{ 1,1 };

    // Gizmo state for cursor management
    bool m_wasUsingGizmo = false;

    bool m_isHovered = false;

    // Helper methods
    void drawToolbar(const ImVec2& viewportTopLeft);

    void processViewportSelection(const ImVec2& viewportContentStart,
        const ImVec2& viewportPanelSize,
        const glm::mat4& projM, const glm::mat4& viewM,
        bool isOverGizmo, int mouseX, int glMouseY);

    void processGizmo(const ImVec2& viewportContentStart,
        const ImVec2& viewportPanelSize,
        const glm::mat4& viewM,
        const glm::mat4& projM);

    bool toolbarButton(const char* label, Tool buttonTool);

    // GPU picking methods
    EntityID pickEntityGPU(int mouseX, int glMouseY,
        int viewportWidth, int viewportHeight,
        const glm::mat4& projM, const glm::mat4& viewM);

    std::unordered_set<EntityID> pickEntitiesInBoxGPU(
        const ImVec2& startPos,
        const ImVec2& endPos,
        const ImVec2& viewportContentStart,
        const ImVec2& viewportPanelSize,
        const glm::mat4& projM,
        const glm::mat4& viewM);
};

#endif