#ifndef VIEWPORTPANEL_H
#define VIEWPORTPANEL_H

#include "Panel.h"
#include "Types.h"
#include "imgui.h"
#include <glm.hpp>
#include <vector>
#include <memory>

class Stage;
class Framebuffer;
class RenderProcess;
class GridRenderer;
class Camera;
class Shader;
class AssetManager;

enum class Tool { Select, Move, Rotate, Scale };

class ViewportPanel : public Panel {
public:
    ViewportPanel(Stage& stage,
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
        float& gridThickness);
    ~ViewportPanel() = default;

    void Draw() override;
    void Update(float deltaTime);
    const char* GetPanelName() const override { return "3D Viewport"; }

private:
    Stage& m_stage;
    Framebuffer& m_viewportFBO;
    RenderProcess& m_renderProcess;
    GridRenderer& m_gridRenderer;
    Camera& m_camera;
    std::shared_ptr<Shader> m_mainShader;
    AssetManager& m_assetManager;
    std::vector<EntityID>& m_selectedEntities;
    EntityID& m_entityPendingModelLoad;
    Tool& m_currentTool;
    bool& m_showGrid;
    float& m_gridThickness;

    bool m_isDraggingSelection = false;
    ImVec2 m_selectionStartPos;

    // Helper methods
    void drawToolbar(const ImVec2& viewportTopLeft);
    void processViewportSelection(const ImVec2& viewportContentStart,
        const ImVec2& viewportPanelSize,
        const glm::mat4& projM,
        const glm::mat4& viewM,
        bool isOverGizmo);
    void processGizmo(const ImVec2& viewportContentStart,
        const ImVec2& viewportPanelSize,
        const glm::mat4& viewM,
        const glm::mat4& projM);
    bool toolbarButton(const char* label, Tool buttonTool);
};

#endif // VIEWPORTPANEL_H