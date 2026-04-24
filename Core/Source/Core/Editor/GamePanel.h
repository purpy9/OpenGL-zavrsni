#ifndef GAMEPANEL_H
#define GAMEPANEL_H

#include "Panel.h"
#include "../Engine/ProjectSettings.h"

class Framebuffer;
class Stage;
class RenderProcess;

class GamePanel : public Panel {
public:
    // We pass in the Stage, FBO, RenderProcess, and Settings so it can draw!
    GamePanel(Stage& stage, Framebuffer& gameFBO, RenderProcess& renderProcess, ProjectSettings& projectSettings);
    ~GamePanel() = default;

    void Draw() override;
    const char* GetPanelName() const override { return "Game"; }

    bool IsFocused() const { return m_isFocused; }

private:
    Stage& m_stage;
    Framebuffer& m_gameFBO;
    RenderProcess& m_renderProcess;
    ProjectSettings& m_projectSettings;
    bool m_isFocused = false;
    int m_currentAspectIndex = 0;
};

#endif // !GAMEPANEL_H