#include "CommandHistory.h"

#include "../Engine/Logger.h"

CommandHistory::CommandHistory(size_t maxHistory) : m_maxHistory(maxHistory) {}

void CommandHistory::ExecuteCommand(std::unique_ptr<ICommand> command) {
    // If we are back in time and execute a NEW command, we destroy the alternate future timeline
    if (m_currentIndex < m_commands.size()) {
        m_commands.erase(m_commands.begin() + m_currentIndex, m_commands.end());
    }

    command->Execute();
    m_commands.push_back(std::move(command));

    // Enforce the 256 action limit by popping the oldest command
    if (m_commands.size() > m_maxHistory) {
        m_commands.erase(m_commands.begin());
    }
    else {
        m_currentIndex++;
    }
}

void CommandHistory::Undo() {
    if (CanUndo()) {
        m_currentIndex--;
        m_commands[m_currentIndex]->Undo();
        MANGO_CORE_TRACE << "Undo action performed.";
    }
}

void CommandHistory::Redo() {
    if (CanRedo()) {
        m_commands[m_currentIndex]->Execute();
        m_currentIndex++;
        MANGO_CORE_TRACE << "Redo action performed.";
    }
}

void CommandHistory::Clear() {
    m_commands.clear();
    m_currentIndex = 0;
}

void CommandHistory::SetMaxHistory(size_t maxHistory) {
    m_maxHistory = maxHistory;
    while (m_commands.size() > m_maxHistory) {
        m_commands.erase(m_commands.begin());
        if (m_currentIndex > 0) m_currentIndex--;
    }
}

bool CommandHistory::CanUndo() const {
    return m_currentIndex > 0;
}

bool CommandHistory::CanRedo() const {
    return m_currentIndex < m_commands.size();
}