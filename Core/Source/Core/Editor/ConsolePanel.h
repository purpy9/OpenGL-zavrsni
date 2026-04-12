#ifndef CONSOLEPANEL_H
#define CONSOLEPANEL_H

#include "Panel.h"

class ConsolePanel : public Panel {
public:
    ConsolePanel() = default;
    ~ConsolePanel() = default;

    void Draw() override;
    const char* GetPanelName() const override { return "Console"; }

private:
    bool m_AutoScroll = true;
    bool m_ShowInfo = true;
    bool m_ShowWarn = true;
    bool m_ShowError = true;
};

#endif // CONSOLEPANEL_H