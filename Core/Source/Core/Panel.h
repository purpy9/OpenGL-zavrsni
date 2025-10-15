#ifndef PANEL_H
#define PANEL_H

#include <string>
#include <memory>

class Stage;
class EventBus;

class Panel {
public:
    virtual ~Panel() = default;

    virtual void Draw() = 0;
    virtual const char* GetPanelName() const = 0;

    // Optional: Enable/disable panel
    virtual bool IsEnabled() const { return m_enabled; }
    virtual void SetEnabled(bool enabled) { m_enabled = enabled; }

protected:
    bool m_enabled = true;
};

#endif // PANEL_H