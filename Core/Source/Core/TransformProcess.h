#ifndef TRANSFORMPROCESS_H
#define TRANSFORMPROCESS_H

#include <glm.hpp>
#include "Types.h" 

class Stage;

class TransformProcess {
public:
    void Update(Stage& stage, float deltaTime);

private:
    // Recursive function to update parents before children
    void UpdateEntityTransform(Stage& stage, EntityID entityId, const glm::mat4& parentWorldMatrix, bool forceUpdate);
};

#endif