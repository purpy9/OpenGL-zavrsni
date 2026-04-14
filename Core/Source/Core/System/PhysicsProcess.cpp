#include "PhysicsProcess.h"

#include "../ECS/Stage.h"
#include "../ECS/Entity.h"
#include "../ECS/TransformModule.h"
#include "../ECS/RigidBodyModule.h"
#include "../ECS/ColliderModule.h"
#include "../Engine/Logger.h"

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
#include <cstdarg>

using namespace JPH;

// ==========================================
// 1. JOLT CALLBACKS (MUST BE AT THE TOP)
// ==========================================

// Intercept Jolt's internal logs and send them to Mango's Console!
static void TraceImpl(const char* inFMT, ...) {
	va_list list;
	va_start(list, inFMT);
	char buffer[1024];
	vsnprintf(buffer, sizeof(buffer), inFMT, list);
	va_end(list);

	// Send it to the Mango Console
	MANGO_CORE_TRACE << "[JOLT] " << buffer;
}

#ifdef JPH_ENABLE_ASSERTS
static bool AssertFailedImpl(const char* inExpression, const char* inMessage, const char* inFile, uint32_t inLine) {
	MANGO_CORE_FATAL << "[JOLT ASSERT] " << inFile << ":" << inLine << " (" << inExpression << ") " << (inMessage ? inMessage : "");
	return true;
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

	MANGO_CORE_INFO << "Jolt Physics System Initialized Successfully!" << "\n";
}

void PhysicsProcess::Update(Stage& stage, float deltaTime, int collisionSteps, bool isPlaying) {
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
	const float MIN_JOLT_SIZE = 0.051f; // Prevents the Convex Radius crash

	for (auto& [id, entity] : stage.GetEntities()) {
		auto* rigidBody = entity->GetModule<RigidBodyModule>();
		auto* transform = entity->GetModule<TransformModule>();

		if (rigidBody && transform) {

			JPH::Ref<JPH::Shape> joltShape = nullptr;
			glm::vec3 scale = glm::max(glm::abs(transform->GetScale()), glm::vec3(0.001f));

			// 1. Build the Shape safely
			for (auto* box : entity->GetModules<BoxColliderModule>()) {
				glm::vec3 finalSize = glm::max(box->halfExtents * scale, glm::vec3(MIN_JOLT_SIZE));

				auto result = BoxShapeSettings(Vec3(finalSize.x, finalSize.y, finalSize.z)).Create();
				if (!result.HasError()) joltShape = result.Get();
			}

			for (auto* sphere : entity->GetModules<SphereColliderModule>()) {
				float maxScale = std::max({ scale.x, scale.y, scale.z });
				float finalRadius = std::max(sphere->radius * maxScale, MIN_JOLT_SIZE);

				auto result = SphereShapeSettings(finalRadius).Create();
				if (!result.HasError()) joltShape = result.Get();
			}

			for (auto* capsule : entity->GetModules<CapsuleColliderModule>()) {
				float heightScale = capsule->isHorizontal ? scale.y : scale.z;
				float radiusScale = capsule->isHorizontal ? std::max(scale.x, scale.z) : std::max(scale.x, scale.y);

				float finalRadius = std::max(capsule->radius * radiusScale, MIN_JOLT_SIZE);
				float finalHalfHeight = std::max(capsule->halfHeight * heightScale, MIN_JOLT_SIZE);

				JPH::Ref<JPH::ShapeSettings> capSettings = new JPH::CapsuleShapeSettings(finalHalfHeight, finalRadius);

				if (capsule->isHorizontal) {
					auto result = JPH::RotatedTranslatedShapeSettings(JPH::Vec3::sZero(), JPH::Quat::sRotation(JPH::Vec3::sAxisX(), JPH_PI / 2.0f), capSettings).Create();
					if (!result.HasError()) joltShape = result.Get();
				}
				else {
					auto result = capSettings->Create();
					if (!result.HasError()) joltShape = result.Get();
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

			// Extract WORLD position and NORMALIZED WORLD rotation for Jolt
			glm::vec3 worldPos(transform->WorldMatrix[3]);
			glm::quat worldRot = glm::normalize(glm::quat_cast(transform->WorldMatrix));

			// 3. Create or Update the Jolt Body!
			if (!rigidBody->isInitialized) {
				BodyCreationSettings settings(joltShape, RVec3(worldPos.x, worldPos.y, worldPos.z), Quat(worldRot.x, worldRot.y, worldRot.z, worldRot.w), joltMotionType, joltLayer);
				settings.mFriction = rigidBody->friction;
				settings.mRestitution = rigidBody->restitution;
				settings.mAllowDynamicOrKinematic = true;

				if (rigidBody->useCCD) {
					settings.mMotionQuality = JPH::EMotionQuality::LinearCast;
				}
				else {
					settings.mMotionQuality = JPH::EMotionQuality::Discrete;
				}

				Body* body = bodyInterface.CreateBody(settings);
				bodyInterface.AddBody(body->GetID(), JPH::EActivation::Activate);

				rigidBody->bodyID = body->GetID();
				rigidBody->isInitialized = true;
				m_activeBodies[id] = body->GetID();
			}
			else if (!isPlaying) {
				// Editor update (Gizmo tracking)
				bodyInterface.SetShape(rigidBody->bodyID, joltShape, false, JPH::EActivation::DontActivate);
				bodyInterface.SetMotionQuality(rigidBody->bodyID, rigidBody->useCCD ? JPH::EMotionQuality::LinearCast : JPH::EMotionQuality::Discrete);
				bodyInterface.SetFriction(rigidBody->bodyID, rigidBody->friction);
				bodyInterface.SetRestitution(rigidBody->bodyID, rigidBody->restitution);
				bodyInterface.SetMotionType(rigidBody->bodyID, joltMotionType, JPH::EActivation::Activate);
				bodyInterface.SetObjectLayer(rigidBody->bodyID, joltLayer);

				bodyInterface.SetPositionAndRotation(
					rigidBody->bodyID,
					JPH::RVec3(worldPos.x, worldPos.y, worldPos.z),
					JPH::Quat(worldRot.x, worldRot.y, worldRot.z, worldRot.w),
					JPH::EActivation::Activate
				);
				bodyInterface.SetLinearAndAngularVelocity(rigidBody->bodyID, JPH::Vec3::sZero(), JPH::Vec3::sZero());
			}
		}
	}

	// ==========================================
		// PHASE 2: STEP THE SIMULATION (ONLY IF PLAYING)
		// ==========================================
	if (isPlaying) {
		const int cCollisionSteps = 3;
		m_physicsSystem->Update(deltaTime, collisionSteps, m_tempAllocator, m_jobSystem);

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

	//// ==========================================
	//// PHASE 4: GENERATE DEBUG GRAPHICS
	//// ==========================================
	//	if (m_DebugRenderer) {
	//		m_DebugRenderer->Clear();					// Clear the lines from the previous frame
	//
	//		JPH::BodyManager::DrawSettings drawSettings;
	//		drawSettings.mDrawBoundingBox = false;
	//		drawSettings.mDrawShape = true;            // <--- MASTER SWITCH: Must be true!
	//		drawSettings.mDrawShapeWireframe = true;   // <--- STYLE: Tells the shape to draw as a clean wireframe
	//
	//		// Hand our renderer to Jolt, and it will fill our vector with lines!
	//		m_physicsSystem->DrawBodies(drawSettings, m_DebugRenderer);
	//	}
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

void PhysicsProcess::DrawDebugColliders(Stage& stage, const std::vector<EntityID>& selectedEntities) {
	if (!m_DebugRenderer) return;

	m_DebugRenderer->Clear(); // Clear old lines

	for (EntityID id : selectedEntities) {
		Entity* entity = stage.GetEntity(id);
		if (!entity) continue;

		auto* transform = entity->GetModule<TransformModule>();
		if (!transform) continue;

		glm::mat4 worldMatrix = transform->WorldMatrix;
		glm::vec3 scale = transform->GetScale();
		glm::vec3 safeScale = glm::max(glm::abs(scale), glm::vec3(0.001f));

		// Get absolute world positions for Jolt
		glm::vec3 worldPos(worldMatrix[3]);
		//glm::quat worldRot = glm::quat_cast(worldMatrix);
		glm::quat worldRot = glm::normalize(glm::quat_cast(worldMatrix));

		JPH::Vec3 joltPos(worldPos.x, worldPos.y, worldPos.z);
		JPH::Quat joltRot(worldRot.x, worldRot.y, worldRot.z, worldRot.w);

		// Corrected: Using RMat44
		JPH::RMat44 joltTransform = JPH::RMat44::sRotationTranslation(joltRot, joltPos);

		// 1. Draw ALL Box Colliders
		for (auto* box : entity->GetModules<BoxColliderModule>()) {
			JPH::Vec3 hExt(box->halfExtents.x * safeScale.x,
				box->halfExtents.y * safeScale.y,
				box->halfExtents.z * safeScale.z);

			JPH::BoxShapeSettings settings(hExt);
			if (auto result = settings.Create(); !result.HasError()) {
				JPH::Vec3 offset(box->offset.x * safeScale.x, box->offset.y * safeScale.y, box->offset.z * safeScale.z);

				// Corrected: Using Mat44 for local translation
				JPH::RMat44 finalTransform = joltTransform * JPH::Mat44::sTranslation(offset);

				result.Get()->Draw(m_DebugRenderer, finalTransform, JPH::Vec3::sReplicate(1.0f), JPH::Color::sGreen, false, true);
			}
		}

		// 2. Draw ALL Sphere Colliders
		for (auto* sphere : entity->GetModules<SphereColliderModule>()) {
			float maxScale = glm::max(safeScale.x, glm::max(safeScale.y, safeScale.z));
			JPH::SphereShapeSettings settings(sphere->radius * maxScale);

			if (auto result = settings.Create(); !result.HasError()) {
				JPH::Vec3 offset(sphere->offset.x * safeScale.x, sphere->offset.y * safeScale.y, sphere->offset.z * safeScale.z);

				JPH::RMat44 finalTransform = joltTransform * JPH::Mat44::sTranslation(offset);

				result.Get()->Draw(m_DebugRenderer, finalTransform, JPH::Vec3::sReplicate(1.0f), JPH::Color::sGreen, false, true);
			}
		}

		// 3. Draw ALL Capsule Colliders
		for (auto* capsule : entity->GetModules<CapsuleColliderModule>()) {
			float maxScaleXZ = glm::max(safeScale.x, safeScale.z);
			JPH::CapsuleShapeSettings settings(capsule->halfHeight * safeScale.y, capsule->radius * maxScaleXZ);

			if (auto result = settings.Create(); !result.HasError()) {
				JPH::Vec3 offset(capsule->offset.x * safeScale.x, capsule->offset.y * safeScale.y, capsule->offset.z * safeScale.z);

				JPH::Mat44 localOffset = JPH::Mat44::sTranslation(offset);

				// 2. Apply the Z-Up Fix Rotations!
				if (!capsule->isHorizontal) {
					// VERTICAL: Pitch Jolt's default Y-capsule up 90 degrees around the X-axis to align with Z (Sky)
					localOffset = localOffset * JPH::Mat44::sRotation(JPH::Quat::sRotation(JPH::Vec3::sAxisX(), glm::radians(90.0f)));
				}
				else {
					// HORIZONTAL: Jolt's default Y-capsule is already horizontal! 
					// We rotate it 90 degrees around Z just so it aligns with the X-axis.
					localOffset = localOffset * JPH::Mat44::sRotation(JPH::Quat::sRotation(JPH::Vec3::sAxisZ(), glm::radians(90.0f)));
				}

				JPH::RMat44 finalTransform = joltTransform * localOffset;
				result.Get()->Draw(m_DebugRenderer, finalTransform, JPH::Vec3::sReplicate(1.0f), JPH::Color::sGreen, false, true);
			}
		}
	}
}

void PhysicsProcess::SetGravity(const glm::vec3& gravity) {
	if (m_physicsSystem) {
		m_physicsSystem->SetGravity(JPH::Vec3(gravity.x, gravity.y, gravity.z));
	}
}