#include "ConsolePanel.h"
#include "Logger.h"
#include "imgui.h"

void ConsolePanel::Draw() {
    ImGui::Begin(GetPanelName());

    // Toolbar
    if (ImGui::Button("Clear")) { Logger::Clear(); }
    ImGui::SameLine();
    ImGui::Checkbox("Auto-Scroll", &m_AutoScroll);

    // THE FIX: Standard ImGui spacing and text instead of internal macros
    ImGui::SameLine(0.0f, 15.0f);
    ImGui::TextDisabled("|");
    ImGui::SameLine(0.0f, 15.0f);

    ImGui::Checkbox("Info", &m_ShowInfo);
    ImGui::SameLine();
    ImGui::Checkbox("Warnings", &m_ShowWarn);
    ImGui::SameLine();
    ImGui::Checkbox("Errors", &m_ShowError);

    ImGui::Separator();

    // Scrollable Region
    ImGui::BeginChild("ScrollingRegion", ImVec2(0, 0), false, ImGuiWindowFlags_HorizontalScrollbar);

    auto messages = Logger::GetMessages();

    for (const auto& msg : messages) {
        if (!m_ShowInfo && (msg.level == LogLevel::Trace || msg.level == LogLevel::Info)) continue;
        if (!m_ShowWarn && msg.level == LogLevel::Warn) continue;
        if (!m_ShowError && (msg.level == LogLevel::Error || msg.level == LogLevel::Fatal)) continue;

        ImVec4 color;
        bool hasColor = true;

        if (msg.level == LogLevel::Trace) color = ImVec4(0.6f, 0.6f, 0.6f, 1.0f); // Gray
        else if (msg.level == LogLevel::Info) hasColor = false; // Default ImGui text color
        else if (msg.level == LogLevel::Warn) color = ImVec4(1.0f, 0.8f, 0.2f, 1.0f); // Yellow
        else if (msg.level == LogLevel::Error) color = ImVec4(1.0f, 0.3f, 0.3f, 1.0f); // Red
        else if (msg.level == LogLevel::Fatal) color = ImVec4(1.0f, 0.0f, 0.0f, 1.0f); // Bright Red

        if (hasColor) ImGui::PushStyleColor(ImGuiCol_Text, color);

        ImGui::TextUnformatted(("[" + msg.timeStr + "] " + msg.message).c_str());

        if (hasColor) ImGui::PopStyleColor();
    }

    if (m_AutoScroll && ImGui::GetScrollY() >= ImGui::GetScrollMaxY()) {
        ImGui::SetScrollHereY(1.0f);
    }

    ImGui::EndChild();
    ImGui::End();
}