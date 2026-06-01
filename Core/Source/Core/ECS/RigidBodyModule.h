#ifndef RIGIDBODYMODULE_H
#define RIGIDBODYMODULE_H

#include "Module.h"
#include <Jolt/Jolt.h>
#include <Jolt/Physics/Body/BodyID.h>

enum class MotionType {
    Static,		// Doesn't move (Floors, Walls)
    Kinematic,	// Moves only when YOU tell it to via code (Moving platforms)
    Dynamic		// Fully affected by gravity and getting hit by other objects (Crates, players)
};

struct RigidBodyModule : public Module {
    JPH::BodyID bodyID;
    MotionType motionType = MotionType::Dynamic;
    float mass = 1.0f;
    float friction = 0.2f;
    float restitution = 0.0f;
    glm::vec3 velocity = glm::vec3(0.0f);
    glm::vec3 appliedForce = glm::vec3(0.0f);

    bool useCCD = false;
    bool isInitialized = false;

    glm::vec3 pendingImpulse = glm::vec3(0.0f);
    bool setVelocityNextFrame = false;
    glm::vec3 pendingVelocity = glm::vec3(0.0f);

    void AddForce(const glm::vec3& force) { appliedForce += force; }
    void AddImpulse(const glm::vec3& impulse) { pendingImpulse += impulse; }
    void SetVelocity(const glm::vec3& vel) { pendingVelocity = vel; setVelocityNextFrame = true; }
};

#endif // !RIGIDBODYMODULE_H