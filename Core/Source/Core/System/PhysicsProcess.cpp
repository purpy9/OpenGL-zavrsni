#include "PhysicsProcess.h"

#include "../ECS/Stage.h"
#include "../ECS/Entity.h"
#include "../ECS/TransformModule.h"
#include "../ECS/RigidBodyModule.h"
#include "../ECS/ColliderModule.h"
#include "../ECS/RenderModule.h"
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
#include <Jolt/Physics/Collision/Shape/MeshShape.h>
#include <Jolt/Physics/Collision/Shape/RotatedTranslatedShape.h>
#include <cstdarg>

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

PhysicsProcess::~PhysicsProcess() { Shutdown(); }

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

    MANGO_CORE_INFO << "Jolt Physics System Initialized Successfully!\n";
}

void PhysicsProcess::Update(Stage& stage, float deltaTime, int collisionSteps, bool isPlaying) {
    if (!m_physicsSystem) return;

    JPH::BodyInterface& bodyInterface = m_physicsSystem->GetBodyInterface();

    // ==========================================
        // PHASE 0: CLEANUP ORPHANED BODIES
        // ==========================================
    for (auto it = m_activeBodies.begin(); it != m_activeBodies.end(); ) {
        EntityID id = it->first;
        JPH::BodyID trackedBodyID = it->second;
        Entity* entity = stage.GetEntity(id);

        bool shouldDestroy = false;

        if (!entity) {
            shouldDestroy = true; // The entity was completely destroyed
        }
        else {
            auto* rb = entity->GetModule<RigidBodyModule>();
            if (!rb) {
                shouldDestroy = true; // The RigidBody component was removed
            }
            // STAGE RELOAD DETECTED: 
            // If the entity exists but the RigidBody is uninitialized or the BodyID doesn't match,
            // it means Stage::Clear() recycled the EntityID for a brand new object!
            else if (!rb->isInitialized || rb->bodyID != trackedBodyID) {
                shouldDestroy = true;
            }
        }

        if (shouldDestroy) {
            bodyInterface.RemoveBody(trackedBodyID);
            bodyInterface.DestroyBody(trackedBodyID);
            it = m_activeBodies.erase(it);
        }
        else {
            ++it;
        }
    }

    // ==========================================
    // PHASE 1: CREATE OR UPDATE BODIES
    // ==========================================
    const float MIN_JOLT_SIZE = 0.051f;

    for (auto& [id, entity] : stage.GetEntities()) {
        auto* rigidBody = entity->GetModule<RigidBodyModule>();
        auto* transform = entity->GetModule<TransformModule>();

        if (rigidBody && transform) {
            JPH::Ref<JPH::Shape> joltShape = nullptr;
            glm::vec3 scale = glm::max(glm::abs(transform->GetScale()), glm::vec3(0.001f));
            bool isSensor = false;

            // 1. Build the Shape safely with OFFSETS
            for (auto* box : entity->GetModules<BoxColliderModule>()) {
                glm::vec3 finalSize = glm::max(box->halfExtents * scale, glm::vec3(MIN_JOLT_SIZE));

                // FIXED: Use 'new' so Jolt's Ref-counter can safely delete it later!
                JPH::Ref<JPH::BoxShapeSettings> boxSettings = new JPH::BoxShapeSettings(Vec3(finalSize.x, finalSize.y, finalSize.z));

                JPH::Vec3 offset(box->offset.x * scale.x, box->offset.y * scale.y, box->offset.z * scale.z);
                auto result = JPH::RotatedTranslatedShapeSettings(offset, JPH::Quat::sIdentity(), boxSettings).Create();

                if (!result.HasError()) {
                    joltShape = result.Get();
                    isSensor = box->isSensor;
                }
            }

            for (auto* sphere : entity->GetModules<SphereColliderModule>()) {
                float maxScale = std::max({ scale.x, scale.y, scale.z });
                float finalRadius = std::max(sphere->radius * maxScale, MIN_JOLT_SIZE);

                // FIXED: Use 'new'
                JPH::Ref<JPH::SphereShapeSettings> sphereSettings = new JPH::SphereShapeSettings(finalRadius);

                JPH::Vec3 offset(sphere->offset.x * scale.x, sphere->offset.y * scale.y, sphere->offset.z * scale.z);
                auto result = JPH::RotatedTranslatedShapeSettings(offset, JPH::Quat::sIdentity(), sphereSettings).Create();

                if (!result.HasError()) {
                    joltShape = result.Get();
                    isSensor = sphere->isSensor;
                }
            }

            for (auto* capsule : entity->GetModules<CapsuleColliderModule>()) {
                float heightScale = capsule->isHorizontal ? scale.y : scale.z;
                float radiusScale = capsule->isHorizontal ? std::max(scale.x, scale.z) : std::max(scale.x, scale.y);

                float finalRadius = std::max(capsule->radius * radiusScale, MIN_JOLT_SIZE);
                float finalHalfHeight = std::max(capsule->halfHeight * heightScale, MIN_JOLT_SIZE);
                JPH::Ref<JPH::ShapeSettings> capSettings = new JPH::CapsuleShapeSettings(finalHalfHeight, finalRadius);

                JPH::Vec3 offset(capsule->offset.x * scale.x, capsule->offset.y * scale.y, capsule->offset.z * scale.z);

                JPH::Quat rot = capsule->isHorizontal ?
                    JPH::Quat::sRotation(JPH::Vec3::sAxisZ(), JPH_PI / 2.0f) :
                    JPH::Quat::sRotation(JPH::Vec3::sAxisX(), JPH_PI / 2.0f);

                auto result = JPH::RotatedTranslatedShapeSettings(offset, rot, capSettings).Create();
                if (!result.HasError()) {
                    joltShape = result.Get();
                    isSensor = capsule->isSensor;
                }
            }

            // MESH COLLIDER: Extracts raw vertices from RenderModule
            for (auto* meshCol : entity->GetModules<MeshColliderModule>()) {
                auto* renderMod = entity->GetModule<RenderModule>();
                if (renderMod && renderMod->model) {
                    JPH::TriangleList triangles;

                    // FIXED: Use GetMeshes(), GetIndices(), GetVertices(), and capital 'Position'
                    for (const auto& mesh : renderMod->model->GetMeshes()) {
                        const auto& vertices = mesh.GetVertices();
                        const auto& indices = mesh.GetIndices();

                        for (size_t i = 0; i < indices.size(); i += 3) {
                            glm::vec3 v0 = vertices[indices[i]].Position * scale;
                            glm::vec3 v1 = vertices[indices[i + 1]].Position * scale;
                            glm::vec3 v2 = vertices[indices[i + 2]].Position * scale;

                            triangles.push_back(JPH::Triangle(
                                JPH::Float3(v0.x, v0.y, v0.z),
                                JPH::Float3(v1.x, v1.y, v1.z),
                                JPH::Float3(v2.x, v2.y, v2.z)
                            ));
                        }
                    }

                    if (!triangles.empty()) {
                        JPH::MeshShapeSettings meshSettings(triangles);
                        auto result = meshSettings.Create();
                        if (!result.HasError()) {
                            joltShape = result.Get();
                            isSensor = meshCol->isSensor;
                        }
                    }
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

            glm::vec3 worldPos(transform->WorldMatrix[3]);
            glm::quat worldRot = glm::normalize(glm::quat_cast(transform->WorldMatrix));

            // 3. Create or Update the Jolt Body
            if (!rigidBody->isInitialized) {
                BodyCreationSettings settings(joltShape, RVec3(worldPos.x, worldPos.y, worldPos.z), Quat(worldRot.x, worldRot.y, worldRot.z, worldRot.w), joltMotionType, joltLayer);
                settings.mFriction = rigidBody->friction;
                settings.mRestitution = rigidBody->restitution;
                settings.mAllowDynamicOrKinematic = true;
                settings.mIsSensor = isSensor; // SET TRIGGER FLAG HERE
                settings.mMotionQuality = rigidBody->useCCD ? JPH::EMotionQuality::LinearCast : JPH::EMotionQuality::Discrete;

                Body* body = bodyInterface.CreateBody(settings);
                bodyInterface.AddBody(body->GetID(), JPH::EActivation::Activate);

                rigidBody->bodyID = body->GetID();
                rigidBody->isInitialized = true;
                m_activeBodies[id] = body->GetID();

                transform->physicsDirty = false;
            }
            else if (!isPlaying) {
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
            else if (isPlaying && transform->physicsDirty) {
                // ---> NEW: SCRIPT/UI TELEPORT LOGIC <---
                // A script explicitly wrote to transform.position! 
                // We instantly snap the Jolt body to the new location.
                bodyInterface.SetPositionAndRotation(
                    rigidBody->bodyID,
                    JPH::RVec3(worldPos.x, worldPos.y, worldPos.z),
                    JPH::Quat(worldRot.x, worldRot.y, worldRot.z, worldRot.w),
                    JPH::EActivation::Activate
                );

                // Clear the flag so we don't teleport it again next frame
                transform->physicsDirty = false;
            }
        }
    }

    // ==========================================
        // PHASE 2: STEP THE SIMULATION
        // ==========================================
    if (isPlaying) {
        // ---> NEW: CONSUME LUA PHYSICS COMMANDS BEFORE STEPPING <---
        for (auto& [id, entity] : stage.GetEntities()) {
            auto* rb = entity->GetModule<RigidBodyModule>();

            if (rb && rb->isInitialized && rb->motionType == MotionType::Dynamic) {
                // 1. Apply Instant Impulses (Jumping)
                if (glm::length(rb->pendingImpulse) > 0.001f) {
                    bodyInterface.AddImpulse(rb->bodyID, JPH::Vec3(rb->pendingImpulse.x, rb->pendingImpulse.y, rb->pendingImpulse.z));
                    rb->pendingImpulse = glm::vec3(0.0f); // Clear it!
                }

                // 2. Apply Continuous Forces (Thrusters, Wind)
                if (glm::length(rb->appliedForce) > 0.001f) {
                    bodyInterface.AddForce(rb->bodyID, JPH::Vec3(rb->appliedForce.x, rb->appliedForce.y, rb->appliedForce.z));
                    rb->appliedForce = glm::vec3(0.0f); // Clear it!
                }

                // 3. Explicit Velocity Overrides
                if (rb->setVelocityNextFrame) {
                    bodyInterface.SetLinearVelocity(rb->bodyID, JPH::Vec3(rb->pendingVelocity.x, rb->pendingVelocity.y, rb->pendingVelocity.z));
                    rb->setVelocityNextFrame = false; // Clear it!
                }
            }
        }

        const int cCollisionSteps = 3;
        m_physicsSystem->Update(deltaTime, collisionSteps, m_tempAllocator, m_jobSystem);

        // ==========================================
// PHASE 3: READ BACK PHYSICS RESULTS
// ==========================================
        for (auto& [id, entity] : stage.GetEntities()) {
            auto* rb = entity->GetModule<RigidBodyModule>();
            auto* transform = entity->GetModule<TransformModule>();

            if (!rb || !rb->isInitialized || !transform)
                continue;

            // Static bodies never move — no need to read them back
            if (rb->motionType == MotionType::Static)
                continue;

            JPH::BodyInterface& bodyInterface = m_physicsSystem->GetBodyInterface();

            JPH::RVec3 pos = bodyInterface.GetPosition(rb->bodyID);
            JPH::Quat  rot = bodyInterface.GetRotation(rb->bodyID);
            JPH::Vec3  vel = bodyInterface.GetLinearVelocity(rb->bodyID);

            // Use the "FromPhysics" setters — they set isDirty but NOT physicsDirty,
            // so TransformProcess rebuilds the matrix without triggering a teleport next frame.
            transform->SetPositionFromPhysics({ pos.GetX(), pos.GetY(), pos.GetZ() });
            transform->SetRotationFromPhysics({ rot.GetX(), rot.GetY(), rot.GetZ(), rot.GetW() });

            rb->velocity = { vel.GetX(), vel.GetY(), vel.GetZ() };
        }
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

void PhysicsProcess::DrawDebugColliders(Stage& stage, const std::vector<EntityID>& selectedEntities) {
    if (!m_DebugRenderer) return;

    m_DebugRenderer->Clear();

    for (EntityID id : selectedEntities) {
        Entity* entity = stage.GetEntity(id);
        if (!entity) continue;

        auto* transform = entity->GetModule<TransformModule>();
        if (!transform) continue;

        glm::mat4 worldMatrix = transform->WorldMatrix;
        glm::vec3 scale = transform->GetScale();
        glm::vec3 safeScale = glm::max(glm::abs(scale), glm::vec3(0.001f));

        glm::vec3 worldPos(worldMatrix[3]);
        glm::quat worldRot = glm::normalize(glm::quat_cast(worldMatrix));

        JPH::Vec3 joltPos(worldPos.x, worldPos.y, worldPos.z);
        JPH::Quat joltRot(worldRot.x, worldRot.y, worldRot.z, worldRot.w);
        JPH::RMat44 joltTransform = JPH::RMat44::sRotationTranslation(joltRot, joltPos);

        for (auto* box : entity->GetModules<BoxColliderModule>()) {
            JPH::Vec3 hExt(box->halfExtents.x * safeScale.x, box->halfExtents.y * safeScale.y, box->halfExtents.z * safeScale.z);
            JPH::BoxShapeSettings settings(hExt);
            if (auto result = settings.Create(); !result.HasError()) {
                JPH::Vec3 offset(box->offset.x * safeScale.x, box->offset.y * safeScale.y, box->offset.z * safeScale.z);
                JPH::RMat44 finalTransform = joltTransform * JPH::Mat44::sTranslation(offset);
                result.Get()->Draw(m_DebugRenderer, finalTransform, JPH::Vec3::sReplicate(1.0f), JPH::Color::sGreen, false, true);
            }
        }

        for (auto* sphere : entity->GetModules<SphereColliderModule>()) {
            float maxScale = glm::max(safeScale.x, glm::max(safeScale.y, safeScale.z));
            JPH::SphereShapeSettings settings(sphere->radius * maxScale);
            if (auto result = settings.Create(); !result.HasError()) {
                JPH::Vec3 offset(sphere->offset.x * safeScale.x, sphere->offset.y * safeScale.y, sphere->offset.z * safeScale.z);
                JPH::RMat44 finalTransform = joltTransform * JPH::Mat44::sTranslation(offset);
                result.Get()->Draw(m_DebugRenderer, finalTransform, JPH::Vec3::sReplicate(1.0f), JPH::Color::sGreen, false, true);
            }
        }

        for (auto* capsule : entity->GetModules<CapsuleColliderModule>()) {
            float maxScaleXZ = glm::max(safeScale.x, safeScale.z);
            JPH::CapsuleShapeSettings settings(capsule->halfHeight * safeScale.y, capsule->radius * maxScaleXZ);
            if (auto result = settings.Create(); !result.HasError()) {
                JPH::Vec3 offset(capsule->offset.x * safeScale.x, capsule->offset.y * safeScale.y, capsule->offset.z * safeScale.z);
                JPH::Mat44 localOffset = JPH::Mat44::sTranslation(offset);

                if (!capsule->isHorizontal) {
                    localOffset = localOffset * JPH::Mat44::sRotation(JPH::Quat::sRotation(JPH::Vec3::sAxisX(), glm::radians(90.0f)));
                }
                else {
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

void PhysicsProcess::Clear() {
    if (!m_physicsSystem) return;

    JPH::BodyInterface& bodyInterface = m_physicsSystem->GetBodyInterface();

    for (auto& [id, bodyID] : m_activeBodies) {
        bodyInterface.RemoveBody(bodyID);
        bodyInterface.DestroyBody(bodyID);
    }

    m_activeBodies.clear();
}

void PhysicsProcess::WakeUpAllBodies() {
    if (!m_physicsSystem) return;

    JPH::BodyInterface& bodyInterface = m_physicsSystem->GetBodyInterface();

    // Loop through all active bodies and force them awake so gravity works!
    for (const auto& [entityID, bodyID] : m_activeBodies) {
        bodyInterface.ActivateBody(bodyID);
    }
}