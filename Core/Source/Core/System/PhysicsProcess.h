#ifndef PHYSICSPROCESS_H
#define PHYSICSPROCESS_H

#include "../Engine/Types.h"
#include "../Graphics/DebugRenderer.h"

#include <memory>
#include <unordered_map>
#include <vector>
#include <mutex>
#include <Jolt/Physics/Body/BodyID.h>

namespace JPH {
	class PhysicsSystem;
	class TempAllocatorImpl;
	class JobSystemThreadPool;
}

class Stage;
class BPLayerInterfaceImpl;
class ObjectVsBroadPhaseLayerFilterImpl;
class ObjectLayerPairFilterImpl;
class EngineContactListener;

class PhysicsProcess {
public:
	PhysicsProcess();
	~PhysicsProcess();

	void Init();
	void Update(Stage& stage, float deltaTime, int collisionSteps, bool isPlaying);
	void Shutdown();

	void Clear();

	void DrawDebugColliders(Stage& stage, const std::vector<EntityID>& selectedEntities);

	void SetGravity(const glm::vec3& gravity);

	void WakeUpAllBodies();

	JPH::PhysicsSystem* GetPhysicsSystem() const { return m_physicsSystem; }
	Mango::DebugRenderer* GetDebugRenderer() const { return m_DebugRenderer; }

private:
	JPH::PhysicsSystem* m_physicsSystem = nullptr;
	JPH::TempAllocatorImpl* m_tempAllocator = nullptr;
	JPH::JobSystemThreadPool* m_jobSystem = nullptr;

	BPLayerInterfaceImpl* m_bpLayerInterface = nullptr;
	ObjectVsBroadPhaseLayerFilterImpl* m_objectVsBroadphaseFilter = nullptr;
	ObjectLayerPairFilterImpl* m_objectLayerPairFilter = nullptr;
	EngineContactListener* m_contactListener = nullptr;

	Mango::DebugRenderer* m_DebugRenderer = nullptr;

	std::unordered_map<EntityID, JPH::BodyID> m_activeBodies;
	std::unordered_map<JPH::BodyID, EntityID> m_bodyToEntity; // Reverse lookup for the contact listener
};

#endif // !PHYSICSPROCESS_H