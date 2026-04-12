#ifndef TRANSFORMCOMMAND_H
#define TRANSFORMCOMMAND_H

#include "Command.h"

#include "../Engine/Types.h"

#include <glm.hpp>
#include <gtc/quaternion.hpp>
#include <vector>

class Stage;

class TransformCommand : public ICommand {
public:
	struct TransformData {
		glm::vec3 position;
		glm::quat rotation;
		glm::vec3 scale;
	};

	struct TransformChange {
		EntityID entityID;
		TransformData oldData;
		TransformData newData;
	};

	TransformCommand(Stage& stage, const std::vector<TransformChange>& changes);

	void Execute() override;
	void Undo() override;

private:
	Stage& m_stage;
	std::vector<TransformChange> m_changes;
};

#endif // !TRANSFORMCOMMAND_H