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
	float restitution = 0.0f; // Bounciness (0.0 = thud, 1.0 = superball)

	// Flag to tell our PhysicsProcess if we need to create this body in Jolt next frame
	bool useCCD = false;
	bool isInitialized = false;
};

#endif // !RIGIDBODYMODULE_H