#ifndef TRANSFORMCOMMAND_H
#define TRANSFORMCOMMAND_H

#include "Command.h"

#include "../Engine/Types.h"

#include <glm.hpp>
#include <gtc/quaternion.hpp>

class Stage;

class TransformCommand : public ICommand {
public:
	struct TransformData {
		glm::vec3 position;
		glm::quat rotation;
		glm::vec3 scale;
	};

	TransformCommand(Stage& stage, EntityID entityID, const TransformData& oldData, const TransformData& newData);

	void Execute() override;
	void Undo() override;

private:
	Stage& m_stage;
	EntityID m_entityID;
	TransformData m_oldData;
	TransformData m_newData;
};

#endif // !TRANSFORMCOMMAND_H