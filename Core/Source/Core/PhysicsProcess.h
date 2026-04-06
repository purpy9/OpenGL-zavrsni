#ifndef PHYSICSPROCESS_H
#define PHYSICSPROCES_H

#include <memory>

namespace JPH {
	class PhysicsSystem;
	class TempAllocatorImpl;
	class JobSystemThreadPool;
}

class Stage;
class BPLayerInterfaceImpl;
class ObjectVsBroadPhaseLayerFilterImpl;
class ObjectLayerPairFilterImpl;

class PhysicsProcess {
public:
	PhysicsProcess();
	~PhysicsProcess();

	void Init();
	void Update(Stage& stage, float deltaTime);
	void Shutdown();

	JPH::PhysicsSystem* GetPhysicsSystem() const { return m_physicsSystem; }

private:
	JPH::PhysicsSystem* m_physicsSystem = nullptr;
	JPH::TempAllocatorImpl* m_tempAllocator = nullptr;
	JPH::JobSystemThreadPool* m_jobSystem = nullptr;

	BPLayerInterfaceImpl* m_bpLayerInterface = nullptr;
	ObjectVsBroadPhaseLayerFilterImpl* m_objectVsBroadphaseFilter = nullptr;
	ObjectLayerPairFilterImpl* m_objectLayerPairFilter = nullptr;
};

#endif // !PHYSICSPROCESS_H