#include "PhysicsProcess.h"
#include "Stage.h"
#include <iostream>
#include <cstdarg>

#include <Jolt/Jolt.h>
#include <Jolt/RegisterTypes.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Core/JobSystemThreadPool.h>
#include <Jolt/Physics/PhysicsSettings.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/Collision/ObjectLayer.h>
#include <Jolt/Physics/Collision/BroadPhase/BroadPhaseLayer.h>

#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Body/BodyActivationListener.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/RotatedTranslatedShape.h>

#include "Entity.h"
#include "TransformModule.h"
#include "RigidBodyModule.h"
#include "ColliderModule.h"

using namespace JPH;

// ==========================================
// 1. JOLT CALLBACKS (MUST BE AT THE TOP)
// ==========================================

static void TraceImpl(const char* inFMT, ...) {
	va_list list;
	va_start(list, inFMT);
	char buffer[1024];
	vsnprintf(buffer, sizeof(buffer), inFMT, list);
	va_end(list);
	std::cout << "[JOLT] " << buffer << std::endl;
}

#ifdef JPH_ENABLE_ASSERTS
static bool AssertFailedImpl(const char* inExpression, const char* inMessage, const char* inFile, uint inLine) {
	std::cerr << "[JOLT ASSERT]: " << inFile << ":" << inLine << "\n"
		<< "(" << inExpression << ") " << (inMessage ? inMessage : "") << std::endl;
	return true; // Triggers the breakpoint
}
#endif

// ==========================================
// 2. JOLT COLLISION LAYERS BOILERPLATE
// ==========================================

namespace Layers {
	static constexpr ObjectLayer NON_MOVING = 0;
	static constexpr ObjectLayer MOVING = 1;
	static constexpr ObjectLayer NUM_LAYERS = 2;
}

namespace BroadPhaseLayers {
	static constexpr BroadPhaseLayer NON_MOVING(0);
	static constexpr BroadPhaseLayer MOVING(1);
	static constexpr uint NUM_LAYERS(2);
}

// Maps Object Layers to Broadphase Layers
class BPLayerInterfaceImpl final : public BroadPhaseLayerInterface {
public:
	BPLayerInterfaceImpl() {
		mObjectToBroadPhase[Layers::NON_MOVING] = BroadPhaseLayers::NON_MOVING;
		mObjectToBroadPhase[Layers::MOVING] = BroadPhaseLayers::MOVING;
	}

	virtual uint GetNumBroadPhaseLayers() const override { return BroadPhaseLayers::NUM_LAYERS; }
	virtual BroadPhaseLayer GetBroadPhaseLayer(ObjectLayer inLayer) const override {
		JPH_ASSERT(inLayer < Layers::NUM_LAYERS);
		return mObjectToBroadPhase[inLayer];
	}

#if defined(JPH_EXTERNAL_PROFILE) || defined(JPH_PROFILE_ENABLED)
	virtual const char* GetBroadPhaseLayerName(BroadPhaseLayer inLayer) const override {
		switch ((BroadPhaseLayer::Type)inLayer) {
			case (BroadPhaseLayer::Type)BroadPhaseLayers::NON_MOVING: return "NON_MOVING";
			case (BroadPhaseLayer::Type)BroadPhaseLayers::MOVING: return "MOVING";
			default: JPH_ASSERT(false); return "INVALID";
		}
	}
#endif

private:
	BroadPhaseLayer mObjectToBroadPhase[Layers::NUM_LAYERS];
};

// Determines if an Object Layer can collide with a Broadphase Layer
class ObjectVsBroadPhaseLayerFilterImpl : public ObjectVsBroadPhaseLayerFilter {
public:
	virtual bool ShouldCollide(ObjectLayer inLayer1, BroadPhaseLayer inLayer2) const override {
		switch (inLayer1) {
			case Layers::NON_MOVING: return inLayer2 == BroadPhaseLayers::MOVING;
			case Layers::MOVING: return true;
			default: JPH_ASSERT(false); return false;
		}
	}
};

// Determines if two Object Layers can collide
class ObjectLayerPairFilterImpl : public ObjectLayerPairFilter {
public:
	virtual bool ShouldCollide(ObjectLayer inLayer1, ObjectLayer inLayer2) const override {
		switch (inLayer1) {
			case Layers::NON_MOVING: return inLayer2 == Layers::MOVING;
			case Layers::MOVING: return true;
			default: JPH_ASSERT(false); return false;
		}
	}
};

// ==========================================
// PHYSICS PROCESS IMPLEMENTATION
// ==========================================

PhysicsProcess::PhysicsProcess() {}

PhysicsProcess::~PhysicsProcess() {
	Shutdown();
}

void PhysicsProcess::Init() {
	JPH::Trace = TraceImpl;
	JPH_IF_ENABLE_ASSERTS(JPH::AssertFailed = AssertFailedImpl;)

	RegisterDefaultAllocator();
	Factory::sInstance = new Factory();
	RegisterTypes();

	m_tempAllocator = new TempAllocatorImpl(10 * 1024 * 1024);

	uint maxThreads = std::max(1u, std::thread::hardware_concurrency() - 1);
	m_jobSystem = new JobSystemThreadPool(cMaxPhysicsJobs, cMaxPhysicsBarriers, maxThreads);

	m_bpLayerInterface = new BPLayerInterfaceImpl();
	m_objectVsBroadphaseFilter = new ObjectVsBroadPhaseLayerFilterImpl();
	m_objectLayerPairFilter = new ObjectLayerPairFilterImpl();
	
	m_physicsSystem = new PhysicsSystem();
	const uint cMaxBodies = 10240;
	const uint cNumBodyMutexes = 0;
	const uint cMaxBodyPairs = 10240;
	const uint cMaxContactConstraints = 10240;

	m_physicsSystem->Init(cMaxBodies, cNumBodyMutexes, cMaxBodyPairs, cMaxContactConstraints,
		*m_bpLayerInterface, *m_objectVsBroadphaseFilter, *m_objectLayerPairFilter);

	m_physicsSystem->SetGravity(Vec3(0.0f, 0.0f, -9.81f));

	m_DebugRenderer = new Mango::DebugRenderer();
	JPH::DebugRenderer::sInstance = m_DebugRenderer;

	std::cout << "Jolt Physics System Initialized Successfully!" << std::endl;
}

void PhysicsProcess::Update(Stage& stage, float deltaTime, bool isPlaying) {
	if (!m_physicsSystem) return;

	// The Body Interface is how we talk to Jolt to create and move things
	JPH::BodyInterface& bodyInterface = m_physicsSystem->GetBodyInterface();

	// ==========================================
	// PHASE 0: CLEANUP ORPHANED BODIES (The Ghostbuster)
	// ==========================================
	for (auto it = m_activeBodies.begin(); it != m_activeBodies.end(); ) {
		EntityID id = it->first;
		JPH::BodyID bodyID = it->second;

		Entity* entity = stage.GetEntity(id);

		// If the Entity was deleted, OR the RigidBody module was removed in the UI...
		if (!entity || !entity->HasModule<RigidBodyModule>()) {
			// Tell Jolt to remove it from the simulation and destroy the memory!
			bodyInterface.RemoveBody(bodyID);
			bodyInterface.DestroyBody(bodyID);

			// Remove it from our tracker
			it = m_activeBodies.erase(it);
		}
		else {
			++it;
		}
	}

	// ==========================================
		// PHASE 1: CREATE OR UPDATE BODIES
		// ==========================================
	for (auto& [id, entity] : stage.GetEntities()) {
		auto* rigidBody = entity->GetModule<RigidBodyModule>();
		auto* transform = entity->GetModule<TransformModule>();

		if (rigidBody && transform) {

			JPH::Ref<JPH::Shape> joltShape = nullptr;

			// 1. Build the Shape
			//if (auto* box = entity->GetModule<BoxColliderModule>()) {
			//	glm::vec3 finalSize = box->halfExtents * transform->GetScale();
			//	joltShape = BoxShapeSettings(Vec3(finalSize.x, finalSize.y, finalSize.z)).Create().Get();
			//}

			for (auto* box : entity->GetModules<BoxColliderModule>()) {
				glm::vec3 finalSize = box->halfExtents * transform->GetScale();
				joltShape = BoxShapeSettings(Vec3(finalSize.x, finalSize.y, finalSize.z)).Create().Get();
			}

			//else if (auto* sphere = entity->GetModule<SphereColliderModule>()) {
			//	float scale = std::max({ transform->GetScale().x, transform->GetScale().y, transform->GetScale().z });
			//	joltShape = SphereShapeSettings(sphere->radius * scale).Create().Get();
			//}

			for (auto* sphere : entity->GetModules<SphereColliderModule>()) {
				float scale = std::max({ transform->GetScale().x, transform->GetScale().y, transform->GetScale().z });
				joltShape = SphereShapeSettings(sphere->radius * scale).Create().Get();
			}

			//else if (auto* capsule = entity->GetModule<CapsuleColliderModule>()) {
			//	// Calculate correct scaling depending on orientation
			//	float heightScale = capsule->isHorizontal ? transform->GetScale().y : transform->GetScale().z;
			//	float radiusScale = capsule->isHorizontal ?
			//		std::max(transform->GetScale().x, transform->GetScale().z) :
			//		std::max(transform->GetScale().x, transform->GetScale().y);

			//	// Build the base Y-aligned Capsule
			//	JPH::Ref<JPH::ShapeSettings> capSettings = new JPH::CapsuleShapeSettings(capsule->halfHeight * heightScale, capsule->radius * radiusScale);

			//	if (!capsule->isHorizontal) {
			//		// WAKE UP VERTICAL: Rotate it 90 degrees around the X-axis so it stands up on the Z-axis!
			//		joltShape = JPH::RotatedTranslatedShapeSettings(JPH::Vec3::sZero(), JPH::Quat::sRotation(JPH::Vec3::sAxisX(), JPH_PI / 2.0f), capSettings).Create().Get();
			//	}
			//	else {
			//		// SLEEP HORIZONTAL: Leave it Y-aligned
			//		joltShape = capSettings->Create().Get();
			//	}
			//}

			for (auto* capsule : entity->GetModules<CapsuleColliderModule>()) {
				// Calculate correct scaling depending on orientation
				float heightScale = capsule->isHorizontal ? transform->GetScale().y : transform->GetScale().z;
				float radiusScale = capsule->isHorizontal ?
					std::max(transform->GetScale().x, transform->GetScale().z) :
					std::max(transform->GetScale().x, transform->GetScale().y);
				
				// Build the base Y-aligned Capsule
				JPH::Ref<JPH::ShapeSettings> capSettings = new JPH::CapsuleShapeSettings(capsule->halfHeight * heightScale, capsule->radius * radiusScale);
				
				if (!capsule->isHorizontal) {
					// WAKE UP VERTICAL: Rotate it 90 degrees around the X-axis so it stands up on the Z-axis!
					joltShape = JPH::RotatedTranslatedShapeSettings(JPH::Vec3::sZero(), JPH::Quat::sRotation(JPH::Vec3::sAxisX(), JPH_PI / 2.0f), capSettings).Create().Get();
				}
				else {
					// SLEEP HORIZONTAL: Leave it Y-aligned
					joltShape = capSettings->Create().Get();
				}
			}

			if (!joltShape) continue;

			// 2. Setup Motion Type
			JPH::EMotionType joltMotionType;
			JPH::ObjectLayer joltLayer;

			if (rigidBody->motionType == MotionType::Static) {
				joltMotionType = JPH::EMotionType::Static;
				joltLayer = Layers::NON_MOVING;
			}
			else if (rigidBody->motionType == MotionType::Kinematic) {
				joltMotionType = JPH::EMotionType::Kinematic;
				joltLayer = Layers::MOVING;
			}
			else {
				joltMotionType = JPH::EMotionType::Dynamic;
				joltLayer = Layers::MOVING;
			}

			// 3. Create or Update the Jolt Body!
			if (!rigidBody->isInitialized) {
				glm::vec3 pos = transform->GetPosition();
				glm::quat rot = transform->GetRotation();

				BodyCreationSettings settings(joltShape, RVec3(pos.x, pos.y, pos.z), Quat(rot.x, rot.y, rot.z, rot.w), joltMotionType, joltLayer);
				settings.mFriction = rigidBody->friction;
				settings.mRestitution = rigidBody->restitution;
				settings.mAllowDynamicOrKinematic = true;

				Body* body = bodyInterface.CreateBody(settings);
				bodyInterface.AddBody(body->GetID(), JPH::EActivation::Activate);

				rigidBody->bodyID = body->GetID();
				rigidBody->isInitialized = true;

				// NEW: Register the body in our map so Phase 0 can track it!
				m_activeBodies[id] = body->GetID();
			}
			else if (!isPlaying) {
				// EDITOR MAGIC: Instantly update the Jolt shape if you swap components or drag sliders!
				bodyInterface.SetShape(rigidBody->bodyID, joltShape, false, JPH::EActivation::DontActivate);

				// Sync the physics material in case you drag the friction/bounciness sliders!
				bodyInterface.SetFriction(rigidBody->bodyID, rigidBody->friction);
				bodyInterface.SetRestitution(rigidBody->bodyID, rigidBody->restitution);

				bodyInterface.SetMotionType(rigidBody->bodyID, joltMotionType, JPH::EActivation::Activate);
				bodyInterface.SetObjectLayer(rigidBody->bodyID, joltLayer);

				// NEW: TWO-WAY SYNC! Force the Jolt Body to follow the Gizmo while editing!
				glm::vec3 pos = transform->GetPosition();
				glm::quat rot = transform->GetRotation();

				bodyInterface.SetPositionAndRotation(
					rigidBody->bodyID,
					JPH::RVec3(pos.x, pos.y, pos.z),
					JPH::Quat(rot.x, rot.y, rot.z, rot.w),
					JPH::EActivation::Activate
				);

				// Also reset the velocity so it doesn't carry over leftover momentum from a previous Play session
				bodyInterface.SetLinearAndAngularVelocity(rigidBody->bodyID, JPH::Vec3::sZero(), JPH::Vec3::sZero());
			}
		}
	}

// ==========================================
	// PHASE 2: STEP THE SIMULATION (ONLY IF PLAYING)
	// ==========================================
	if (isPlaying) {
		const int cCollisionSteps = 1;
		m_physicsSystem->Update(deltaTime, cCollisionSteps, m_tempAllocator, m_jobSystem);

		// ==========================================
		// PHASE 3: SYNC JOLT BACK TO THE ENGINE
		// ==========================================
		for (auto& [id, entity] : stage.GetEntities()) {
			auto* rigidBody = entity->GetModule<RigidBodyModule>();
			auto* transform = entity->GetModule<TransformModule>();

			// Only sync objects that actually move! (Ignore static floors to save CPU)
			if (rigidBody && transform && rigidBody->isInitialized && rigidBody->motionType != MotionType::Static) {

				// Ask Jolt where the object is now
				RVec3 position = bodyInterface.GetCenterOfMassPosition(rigidBody->bodyID);
				Quat rotation = bodyInterface.GetRotation(rigidBody->bodyID);

				// Overwrite our engine's Transform so the Renderer draws it in the new spot!
				transform->SetPosition(glm::vec3(position.GetX(), position.GetY(), position.GetZ()));
				transform->SetRotation(glm::quat(rotation.GetW(), rotation.GetX(), rotation.GetY(), rotation.GetZ()));

				// Note: GLM Quaternions are (W, X, Y, Z) constructor order, while Jolt is (X, Y, Z, W) natively. 
				// The code above handles that exact conversion safely!
			}
		}
	}

	// ==========================================
// PHASE 4: GENERATE DEBUG GRAPHICS
// ==========================================
	if (m_DebugRenderer) {
		m_DebugRenderer->Clear();					// Clear the lines from the previous frame

		JPH::BodyManager::DrawSettings drawSettings;
		drawSettings.mDrawBoundingBox = false;
		drawSettings.mDrawShape = true;            // <--- MASTER SWITCH: Must be true!
		drawSettings.mDrawShapeWireframe = true;   // <--- STYLE: Tells the shape to draw as a clean wireframe

		// Hand our renderer to Jolt, and it will fill our vector with lines!
		m_physicsSystem->DrawBodies(drawSettings, m_DebugRenderer);
	}
}

void PhysicsProcess::Shutdown() {
	if (m_physicsSystem) {
		delete m_physicsSystem;
		m_physicsSystem = nullptr;

		delete m_objectLayerPairFilter;
		delete m_objectVsBroadphaseFilter;
		delete m_bpLayerInterface;

		delete m_jobSystem;
		delete m_tempAllocator;

		delete m_DebugRenderer;

		UnregisterTypes();
		delete Factory::sInstance;
		Factory::sInstance = nullptr;
	}
}