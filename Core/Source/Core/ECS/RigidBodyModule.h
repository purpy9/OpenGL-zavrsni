#ifndef RIGIDBODYMODULE_H
#define RIGIDBODYMODULE_H

#include "Module.h"
#include "../Engine/Types.h" // For EntityID
#include <Jolt/Jolt.h>
#include <Jolt/Physics/Body/BodyID.h>
#include <glm.hpp>
#include <gtc/quaternion.hpp>
#include <vector>

enum class MotionType {
	Static,
	Kinematic,
	Dynamic
};

struct RigidBodyModule : public Module {
	JPH::BodyID bodyID;

	MotionType motionType = MotionType::Dynamic;
	float mass = 1.0f;
	float friction = 0.2f;
	float restitution = 0.0f;
	glm::vec3 velocity = glm::vec3(0.0f);
	glm::vec3 appliedForce = glm::vec3(0.0f);

	// --- NEW: Freeze Rotation Constraints ---
	bool freezeRotX = false;
	bool freezeRotY = false;
	bool freezeRotZ = false;

	bool useCCD = false;
	bool isInitialized = false;

	glm::vec3 lastPhysicsWorldPos = glm::vec3(0.0f);
	glm::quat lastPhysicsWorldRot = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
	glm::vec3 lastPhysicsVelocity = glm::vec3(0.0f);

	// --- NEW: Collision Event Queues ---
	std::vector<EntityID> triggerEnters;
	std::vector<EntityID> triggerExits;
};

#endif // !RIGIDBODYMODULE_H