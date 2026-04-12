#ifndef PANELMANAGER_H
#define PANELMANAGER_H
#include "Panel.h"
#include <memory>
#include <vector>
#include <string>
#include <unordered_map>
#include <type_traits>

class PanelManager {
public:
    PanelManager() = default;
    ~PanelManager() = default;

    // Template function to register any Panel-derived type
    template<typename T>
    void RegisterPanel(const std::string& id, std::unique_ptr<T> panel) {
        static_assert(std::is_base_of<Panel, T>::value, "T must derive from Panel");
        if (panel) {
            PanelEntry entry;
            entry.panel = std::move(panel);
            entry.isEnabled = true;
            m_panels[id] = std::move(entry);
        }
    }

    // Enable/disable panels
    void EnablePanel(const std::string& id, bool enabled = true);
    void DisablePanel(const std::string& id);
    void TogglePanel(const std::string& id);

    // Check panel state
    bool IsPanelEnabled(const std::string& id) const;
    bool HasPanel(const std::string& id) const;

    // Draw all enabled panels
    void DrawAllPanels();

    // Get panel by ID (for direct access if needed)
    Panel* GetPanel(const std::string& id);

    // Get list of all panel IDs
    std::vector<std::string> GetPanelIDs() const;

    // Draw a menu for showing/hiding panels
    void DrawPanelMenu();

private:
    struct PanelEntry {
        std::unique_ptr<Panel> panel;
        bool isEnabled = true;
    };

    std::unordered_map<std::string, PanelEntry> m_panels;
};

#endif // PANELMANAGER_H