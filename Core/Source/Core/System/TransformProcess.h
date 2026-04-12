#ifndef TRANSFORMPROCESS_H
#define TRANSFORMPROCESS_H

#include "../Engine/Types.h" 

#include <glm.hpp>

class Stage;

class TransformProcess {
public:
    void Update(Stage& stage, float deltaTime);

private:
    // Recursive function to update parents before children
    void UpdateHierarchyRecursively(Stage& stage, EntityID entityId, const glm::mat4& parentWorld, bool parentDirty);
};

#endif