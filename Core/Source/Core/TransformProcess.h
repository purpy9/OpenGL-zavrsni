#ifndef TRANSFORMPROCESS_H
#define TRANSFORMPROCESS_H

#include "Types.h"
#include <glm.hpp>

class Stage;

class TransformProcess {
public:
	void Update(Stage& stage, float deltaTime);


private:
	void updateEntity(Stage& stage, EntityID entityId, const glm::mat4& parentMatrix);
};

#endif