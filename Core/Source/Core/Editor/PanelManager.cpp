#include "PanelManager.h"
#include "imgui.h"
#include <algorithm>

void PanelManager::EnablePanel(const std::string& id, bool enabled) {
    auto it = m_panels.find(id);
    if (it != m_panels.end()) {
        it->second.isEnabled = enabled;
        it->second.panel->SetEnabled(enabled);
    }
}

void PanelManager::DisablePanel(const std::string& id) {
    EnablePanel(id, false);
}

void PanelManager::TogglePanel(const std::string& id) {
    auto it = m_panels.find(id);
    if (it != m_panels.end()) {
        bool newState = !it->second.isEnabled;
        it->second.isEnabled = newState;
        it->second.panel->SetEnabled(newState);
    }
}

bool PanelManager::IsPanelEnabled(const std::string& id) const {
    auto it = m_panels.find(id);
    return it != m_panels.end() && it->second.isEnabled;
}

bool PanelManager::HasPanel(const std::string& id) const {
    return m_panels.find(id) != m_panels.end();
}

void PanelManager::DrawAllPanels() {
    for (auto& [id, entry] : m_panels) {
        if (entry.isEnabled && entry.panel) {
            entry.panel->Draw();
        }
    }
}

Panel* PanelManager::GetPanel(const std::string& id) {
    auto it = m_panels.find(id);
    return it != m_panels.end() ? it->second.panel.get() : nullptr;
}

std::vector<std::string> PanelManager::GetPanelIDs() const {
    std::vector<std::string> ids;
    ids.reserve(m_panels.size());
    for (const auto& [id, entry] : m_panels) {
        ids.push_back(id);
    }
    return ids;
}

void PanelManager::DrawPanelMenu() {
    if (ImGui::BeginMenu("Panels")) {
        // Sort panel IDs alphabetically for consistent menu order
        auto panelIDs = GetPanelIDs();
        std::sort(panelIDs.begin(), panelIDs.end());

        for (const auto& id : panelIDs) {
            auto it = m_panels.find(id);
            if (it != m_panels.end()) {
                bool isEnabled = it->second.isEnabled;
                const char* panelName = it->second.panel->GetPanelName();

                if (ImGui::MenuItem(panelName, nullptr, isEnabled)) {
                    TogglePanel(id);
                }
            }
        }

        ImGui::EndMenu();
    }
}