#ifndef COMMANDHISTORY_H
#define COMMANDHISTORY_H

#include "Command.h"
#include <vector>
#include <memory>

class CommandHistory {
public:
	CommandHistory(size_t maxHistory = 256);
	~CommandHistory() = default;

	void ExecuteCommand(std::unique_ptr<ICommand> command);
	void Undo();
	void Redo();
	void Clear();

	void SetMaxHistory(size_t maxHistory);
	bool CanUndo() const;
	bool CanRedo() const;

private:
	std::vector<std::unique_ptr<ICommand>> m_commands;
	size_t m_currentIndex = 0;
	size_t m_maxHistory;
};

#endif // !COMMANDHISTORY_H