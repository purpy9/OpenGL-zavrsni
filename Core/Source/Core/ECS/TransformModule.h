#ifndef TRANSFORMMODULE_H
#define TRANSFORMMODULE_H

#include "Module.h"

#include "../Engine/Types.h" 

#include <glm.hpp>
#include <gtc/matrix_transform.hpp>
#include <gtc/quaternion.hpp>
#include <vector>

struct TransformModule : public Module {
public:
    // The calculated matrices
    glm::mat4 LocalMatrix = glm::mat4(1.0f);
    glm::mat4 WorldMatrix = glm::mat4(1.0f);

    // The optimization flag
    bool isDirty = true;

    // Hierarchy Data
    EntityID Parent = INVALID_ENTITY_ID;
    std::vector<EntityID> Children;

    // --- GETTERS ---
    const glm::vec3& GetPosition() const { return m_LocalPosition; }
    const glm::quat& GetRotation() const { return m_LocalRotation; }
    const glm::vec3& GetScale() const { return m_LocalScale; }

    // --- SETTERS (These automatically trigger the update!) ---
    void SetPosition(const glm::vec3& pos) { m_LocalPosition = pos; isDirty = true; }
    void SetRotation(const glm::quat& rot) { m_LocalRotation = rot; isDirty = true; }
    void SetRotation(const glm::vec3& eulerDegrees) { m_LocalRotation = glm::quat(glm::radians(eulerDegrees)); isDirty = true; }
    void AddPosition(const glm::vec3& delta) { m_LocalPosition += delta; isDirty = true; }
    void SetScale(const glm::vec3& scale) {
        glm::vec3 safeScale = scale;
        const float MIN_SCALE = 0.0001f;

        // Prevent any axis from hitting exactly 0.0f to stop Jolt from crashing
        if (std::abs(safeScale.x) < MIN_SCALE) safeScale.x = (safeScale.x < 0.0f) ? -MIN_SCALE : MIN_SCALE;
        if (std::abs(safeScale.y) < MIN_SCALE) safeScale.y = (safeScale.y < 0.0f) ? -MIN_SCALE : MIN_SCALE;
        if (std::abs(safeScale.z) < MIN_SCALE) safeScale.z = (safeScale.z < 0.0f) ? -MIN_SCALE : MIN_SCALE;

        m_LocalScale = safeScale;
        isDirty = true;
    }

private:
    // LOCAL coordinates (Relative to parent)
    glm::vec3 m_LocalPosition = { 0.0f, 0.0f, 0.0f };
    glm::quat m_LocalRotation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
    glm::vec3 m_LocalScale = { 1.0f, 1.0f, 1.0f };
};

#endif // !TRANSFORMMODULE_H