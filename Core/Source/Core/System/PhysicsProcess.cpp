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
#include <Jolt/Physics/Collision/ContactListener.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/MeshShape.h>
#include <Jolt/Physics/Collision/Shape/RotatedTranslatedShape.h>
#include <cstdarg>

using namespace JPH;

// ==========================================
// THREAD-SAFE CONTACT LISTENER
// ==========================================
struct PhysicsContactEvent {
    JPH::BodyID body1;
    JPH::BodyID body2;
    bool isEnter;
};

class EngineContactListener : public JPH::ContactListener {
public:
    std::mutex m_mutex;
    std::vector<PhysicsContactEvent> m_events;

    virtual JPH::ValidateResult OnContactValidate(const JPH::Body& inBody1, const JPH::Body& inBody2, JPH::RVec3Arg inCollisionResult, const JPH::CollideShapeResult& inCollisionResult2) override {
        return JPH::ValidateResult::AcceptAllContactsForThisBodyPair;
    }

    virtual void OnContactAdded(const JPH::Body& inBody1, const JPH::Body& inBody2, const JPH::ContactManifold& inManifold, JPH::ContactSettings& ioSettings) override {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_events.push_back({ inBody1.GetID(), inBody2.GetID(), true });
    }

    virtual void OnContactPersisted(const JPH::Body& inBody1, const JPH::Body& inBody2, const JPH::ContactManifold& inManifold, JPH::ContactSettings& ioSettings) override {}

    virtual void OnContactRemoved(const JPH::SubShapeIDPair& inSubShapePair) override {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_events.push_back({ inSubShapePair.GetBody1ID(), inSubShapePair.GetBody2ID(), false });
    }
};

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

    virtual uint GetNumBroadPhaseLayers() const override {
        return BroadPhaseLayers::NUM_LAYERS;
    }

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

    m_contactListener = new EngineContactListener();

    m_physicsSystem = new PhysicsSystem();
    const uint cMaxBodies = 10240;
    const uint cNumBodyMutexes = 0;
    const uint cMaxBodyPairs = 10240;
    const uint cMaxContactConstraints = 10240;

    m_physicsSystem->Init(cMaxBodies, cNumBodyMutexes, cMaxBodyPairs, cMaxContactConstraints,
        *m_bpLayerInterface, *m_objectVsBroadphaseFilter, *m_objectLayerPairFilter);

    m_physicsSystem->SetContactListener(m_contactListener);
    m_physicsSystem->SetGravity(Vec3(0.0f, 0.0f, -9.81f));

    m_DebugRenderer = new Mango::DebugRenderer();
    JPH::DebugRenderer::sInstance = m_DebugRenderer;
}

void PhysicsProcess::Update(Stage& stage, float deltaTime, int collisionSteps, bool isPlaying) {
    if (!m_physicsSystem) return;

    JPH::BodyInterface& bodyInterface = m_physicsSystem->GetBodyInterface();

    // PHASE 0: CLEANUP
    for (auto it = m_activeBodies.begin(); it != m_activeBodies.end(); ) {
        EntityID id = it->first;
        JPH::BodyID trackedBodyID = it->second;
        Entity* entity = stage.GetEntity(id);

        bool shouldDestroy = false;

        if (!entity) shouldDestroy = true;
        else {
            auto* rb = entity->GetModule<RigidBodyModule>();
            if (!rb) shouldDestroy = true;
            else if (!rb->isInitialized || rb->bodyID != trackedBodyID) shouldDestroy = true;
        }

        if (shouldDestroy) {
            bodyInterface.RemoveBody(trackedBodyID);
            bodyInterface.DestroyBody(trackedBodyID);
            m_bodyToEntity.erase(trackedBodyID);
            it = m_activeBodies.erase(it);
        }
        else ++it;
    }

    // PHASE 1: CREATE OR UPDATE
    const float MIN_JOLT_SIZE = 0.051f;

    for (auto& [id, entity] : stage.GetEntities()) {
        auto* rigidBody = entity->GetModule<RigidBodyModule>();
        auto* transform = entity->GetModule<TransformModule>();

        if (rigidBody && transform) {
            JPH::Ref<JPH::Shape> joltShape = nullptr;
            glm::vec3 scale = glm::max(glm::abs(transform->GetScale()), glm::vec3(0.001f));
            bool isSensor = false;

            for (auto* box : entity->GetModules<BoxColliderModule>()) {
                glm::vec3 finalSize = glm::max(box->halfExtents * scale, glm::vec3(MIN_JOLT_SIZE));
                JPH::Ref<JPH::BoxShapeSettings> boxSettings = new JPH::BoxShapeSettings(Vec3(finalSize.x, finalSize.y, finalSize.z));
                JPH::Vec3 offset(box->offset.x * scale.x, box->offset.y * scale.y, box->offset.z * scale.z);
                auto result = JPH::RotatedTranslatedShapeSettings(offset, JPH::Quat::sIdentity(), boxSettings).Create();
                if (!result.HasError()) { joltShape = result.Get(); isSensor = box->isSensor; }
            }

            for (auto* sphere : entity->GetModules<SphereColliderModule>()) {
                float maxScale = std::max({ scale.x, scale.y, scale.z });
                float finalRadius = std::max(sphere->radius * maxScale, MIN_JOLT_SIZE);
                JPH::Ref<JPH::SphereShapeSettings> sphereSettings = new JPH::SphereShapeSettings(finalRadius);
                JPH::Vec3 offset(sphere->offset.x * scale.x, sphere->offset.y * scale.y, sphere->offset.z * scale.z);
                auto result = JPH::RotatedTranslatedShapeSettings(offset, JPH::Quat::sIdentity(), sphereSettings).Create();
                if (!result.HasError()) { joltShape = result.Get(); isSensor = sphere->isSensor; }
            }

            for (auto* capsule : entity->GetModules<CapsuleColliderModule>()) {
                float heightScale = capsule->isHorizontal ? scale.y : scale.z;
                float radiusScale = capsule->isHorizontal ? std::max(scale.x, scale.z) : std::max(scale.x, scale.y);
                float finalRadius = std::max(capsule->radius * radiusScale, MIN_JOLT_SIZE);
                float finalHalfHeight = std::max(capsule->halfHeight * heightScale, MIN_JOLT_SIZE);
                JPH::Ref<JPH::ShapeSettings> capSettings = new JPH::CapsuleShapeSettings(finalHalfHeight, finalRadius);
                JPH::Vec3 offset(capsule->offset.x * scale.x, capsule->offset.y * scale.y, capsule->offset.z * scale.z);
                JPH::Quat rot = capsule->isHorizontal ? JPH::Quat::sRotation(JPH::Vec3::sAxisZ(), JPH_PI / 2.0f) : JPH::Quat::sRotation(JPH::Vec3::sAxisX(), JPH_PI / 2.0f);
                auto result = JPH::RotatedTranslatedShapeSettings(offset, rot, capSettings).Create();
                if (!result.HasError()) { joltShape = result.Get(); isSensor = capsule->isSensor; }
            }

            for (auto* meshCol : entity->GetModules<MeshColliderModule>()) {
                auto* renderMod = entity->GetModule<RenderModule>();
                if (renderMod && renderMod->model) {
                    JPH::TriangleList triangles;
                    for (const auto& mesh : renderMod->model->GetMeshes()) {
                        const auto& vertices = mesh.GetVertices();
                        const auto& indices = mesh.GetIndices();
                        for (size_t i = 0; i < indices.size(); i += 3) {
                            glm::vec3 v0 = vertices[indices[i]].Position * scale;
                            glm::vec3 v1 = vertices[indices[i + 1]].Position * scale;
                            glm::vec3 v2 = vertices[indices[i + 2]].Position * scale;
                            triangles.push_back(JPH::Triangle(JPH::Float3(v0.x, v0.y, v0.z), JPH::Float3(v1.x, v1.y, v1.z), JPH::Float3(v2.x, v2.y, v2.z)));
                        }
                    }
                    if (!triangles.empty()) {
                        JPH::MeshShapeSettings meshSettings(triangles);
                        auto result = meshSettings.Create();
                        if (!result.HasError()) { joltShape = result.Get(); isSensor = meshCol->isSensor; }
                    }
                }
            }

            if (!joltShape) continue;

            JPH::EMotionType joltMotionType;
            JPH::ObjectLayer joltLayer;

            if (rigidBody->motionType == MotionType::Static) { joltMotionType = JPH::EMotionType::Static; joltLayer = Layers::NON_MOVING; }
            else if (rigidBody->motionType == MotionType::Kinematic) { joltMotionType = JPH::EMotionType::Kinematic; joltLayer = Layers::MOVING; }
            else { joltMotionType = JPH::EMotionType::Dynamic; joltLayer = Layers::MOVING; }

            glm::vec3 worldPos(transform->WorldMatrix[3]);
            glm::quat worldRot = glm::normalize(glm::quat_cast(transform->WorldMatrix));

            if (!rigidBody->isInitialized) {
                BodyCreationSettings settings(joltShape, RVec3(worldPos.x, worldPos.y, worldPos.z), Quat(worldRot.x, worldRot.y, worldRot.z, worldRot.w), joltMotionType, joltLayer);
                settings.mFriction = rigidBody->friction;
                settings.mRestitution = rigidBody->restitution;
                settings.mAllowDynamicOrKinematic = true;
                settings.mIsSensor = isSensor;
                settings.mMotionQuality = rigidBody->useCCD ? JPH::EMotionQuality::LinearCast : JPH::EMotionQuality::Discrete;

                // FREEZE ROTATION MASKING
                JPH::EAllowedDOFs dofs = JPH::EAllowedDOFs::All;
                if (rigidBody->freezeRotX) dofs &= ~JPH::EAllowedDOFs::RotationX;
                if (rigidBody->freezeRotY) dofs &= ~JPH::EAllowedDOFs::RotationY;
                if (rigidBody->freezeRotZ) dofs &= ~JPH::EAllowedDOFs::RotationZ;
                settings.mAllowedDOFs = dofs;

                Body* body = bodyInterface.CreateBody(settings);
                bodyInterface.AddBody(body->GetID(), JPH::EActivation::Activate);

                rigidBody->bodyID = body->GetID();
                rigidBody->isInitialized = true;
                m_activeBodies[id] = body->GetID();
                m_bodyToEntity[body->GetID()] = id; // Store reverse lookup mapping for Sensors!

                rigidBody->lastPhysicsWorldPos = worldPos;
                rigidBody->lastPhysicsWorldRot = worldRot;
                rigidBody->lastPhysicsVelocity = rigidBody->velocity;
            }
            else {
                bool positionOverridden = false;
                bool velocityOverridden = false;

                if (isPlaying) {
                    if (glm::distance(worldPos, rigidBody->lastPhysicsWorldPos) > 0.001f ||
                        glm::abs(glm::dot(worldRot, rigidBody->lastPhysicsWorldRot)) < 0.999f) positionOverridden = true;
                    if (glm::distance(rigidBody->velocity, rigidBody->lastPhysicsVelocity) > 0.001f) velocityOverridden = true;
                }

                if (!isPlaying || positionOverridden) {
                    if (!isPlaying) {
                        bodyInterface.SetShape(rigidBody->bodyID, joltShape, false, JPH::EActivation::DontActivate);
                        bodyInterface.SetMotionQuality(rigidBody->bodyID, rigidBody->useCCD ? JPH::EMotionQuality::LinearCast : JPH::EMotionQuality::Discrete);
                        bodyInterface.SetFriction(rigidBody->bodyID, rigidBody->friction);
                        bodyInterface.SetRestitution(rigidBody->bodyID, rigidBody->restitution);
                        bodyInterface.SetMotionType(rigidBody->bodyID, joltMotionType, JPH::EActivation::Activate);
                        bodyInterface.SetObjectLayer(rigidBody->bodyID, joltLayer);
                    }

                    bodyInterface.SetPositionAndRotation(
                        rigidBody->bodyID,
                        JPH::RVec3(worldPos.x, worldPos.y, worldPos.z),
                        JPH::Quat(worldRot.x, worldRot.y, worldRot.z, worldRot.w),
                        JPH::EActivation::Activate
                    );

                    if (positionOverridden) bodyInterface.ActivateBody(rigidBody->bodyID);
                    else if (!isPlaying) bodyInterface.SetLinearAndAngularVelocity(rigidBody->bodyID, JPH::Vec3::sZero(), JPH::Vec3::sZero());

                    rigidBody->lastPhysicsWorldPos = worldPos;
                    rigidBody->lastPhysicsWorldRot = worldRot;
                }

                if (isPlaying && velocityOverridden) {
                    bodyInterface.SetLinearVelocity(rigidBody->bodyID, JPH::Vec3(rigidBody->velocity.x, rigidBody->velocity.y, rigidBody->velocity.z));
                    bodyInterface.ActivateBody(rigidBody->bodyID);
                    rigidBody->lastPhysicsVelocity = rigidBody->velocity;
                }

                if (isPlaying && glm::length(rigidBody->appliedForce) > 0.001f) {
                    bodyInterface.AddForce(rigidBody->bodyID, JPH::Vec3(rigidBody->appliedForce.x, rigidBody->appliedForce.y, rigidBody->appliedForce.z));
                    bodyInterface.ActivateBody(rigidBody->bodyID);
                    rigidBody->appliedForce = glm::vec3(0.0f);
                }
            }
        }
    }

    // PHASE 2: STEP THE SIMULATION & PROCESS TRIGGERS
    if (isPlaying) {

        // Clear Trigger vectors from the last frame
        for (auto& [id, entity] : stage.GetEntities()) {
            if (auto* rb = entity->GetModule<RigidBodyModule>()) {
                rb->triggerEnters.clear();
                rb->triggerExits.clear();
            }
        }

        const int cCollisionSteps = 3;
        m_physicsSystem->Update(deltaTime, collisionSteps, m_tempAllocator, m_jobSystem);

        // Dequeue multi-threaded Contact Events safely
        {
            std::lock_guard<std::mutex> lock(m_contactListener->m_mutex);
            for (const auto& ev : m_contactListener->m_events) {
                auto it1 = m_bodyToEntity.find(ev.body1);
                auto it2 = m_bodyToEntity.find(ev.body2);

                if (it1 != m_bodyToEntity.end() && it2 != m_bodyToEntity.end()) {
                    Entity* ent1 = stage.GetEntity(it1->second);
                    Entity* ent2 = stage.GetEntity(it2->second);

                    if (ent1 && ent2) {
                        auto* rb1 = ent1->GetModule<RigidBodyModule>();
                        auto* rb2 = ent2->GetModule<RigidBodyModule>();

                        if (ev.isEnter) {
                            if (rb1) rb1->triggerEnters.push_back(it2->second);
                            if (rb2) rb2->triggerEnters.push_back(it1->second);
                        }
                        else {
                            if (rb1) rb1->triggerExits.push_back(it2->second);
                            if (rb2) rb2->triggerExits.push_back(it1->second);
                        }
                    }
                }
            }
            m_contactListener->m_events.clear();
        }

        for (auto& [id, entity] : stage.GetEntities()) {
            auto* rigidBody = entity->GetModule<RigidBodyModule>();
            auto* transform = entity->GetModule<TransformModule>();

            if (rigidBody && transform && rigidBody->isInitialized && rigidBody->motionType != MotionType::Static) {
                RVec3 position = bodyInterface.GetPosition(rigidBody->bodyID);
                Quat rotation = bodyInterface.GetRotation(rigidBody->bodyID);
                Vec3 velocity = bodyInterface.GetLinearVelocity(rigidBody->bodyID);

                glm::vec3 newWorldPos(position.GetX(), position.GetY(), position.GetZ());
                glm::quat newWorldRot(rotation.GetW(), rotation.GetX(), rotation.GetY(), rotation.GetZ());

                transform->SetPosition(newWorldPos);
                transform->SetRotation(newWorldRot);

                glm::mat4 newMatrix = glm::translate(glm::mat4(1.0f), newWorldPos);
                newMatrix *= glm::mat4_cast(newWorldRot);
                newMatrix = glm::scale(newMatrix, transform->GetScale());
                transform->WorldMatrix = newMatrix;

                rigidBody->velocity = glm::vec3(velocity.GetX(), velocity.GetY(), velocity.GetZ());

                rigidBody->lastPhysicsWorldPos = newWorldPos;
                rigidBody->lastPhysicsWorldRot = newWorldRot;
                rigidBody->lastPhysicsVelocity = rigidBody->velocity;
            }
        }
    }
}

void PhysicsProcess::Shutdown() {
    if (m_physicsSystem) {
        delete m_physicsSystem; m_physicsSystem = nullptr;
        delete m_objectLayerPairFilter; delete m_objectVsBroadphaseFilter; delete m_bpLayerInterface;
        delete m_jobSystem; delete m_tempAllocator; delete m_contactListener; delete m_DebugRenderer;
        UnregisterTypes(); delete Factory::sInstance; Factory::sInstance = nullptr;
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
        JPH::RMat44 joltTransform = JPH::RMat44::sRotationTranslation(JPH::Quat(worldRot.x, worldRot.y, worldRot.z, worldRot.w), JPH::Vec3(worldPos.x, worldPos.y, worldPos.z));

        for (auto* box : entity->GetModules<BoxColliderModule>()) {
            if (auto result = JPH::BoxShapeSettings(JPH::Vec3(box->halfExtents.x * safeScale.x, box->halfExtents.y * safeScale.y, box->halfExtents.z * safeScale.z)).Create(); !result.HasError()) {
                JPH::RMat44 finalTransform = joltTransform * JPH::Mat44::sTranslation(JPH::Vec3(box->offset.x * safeScale.x, box->offset.y * safeScale.y, box->offset.z * safeScale.z));
                result.Get()->Draw(m_DebugRenderer, finalTransform, JPH::Vec3::sReplicate(1.0f), JPH::Color::sGreen, false, true);
            }
        }
        for (auto* sphere : entity->GetModules<SphereColliderModule>()) {
            if (auto result = JPH::SphereShapeSettings(sphere->radius * glm::max(safeScale.x, glm::max(safeScale.y, safeScale.z))).Create(); !result.HasError()) {
                JPH::RMat44 finalTransform = joltTransform * JPH::Mat44::sTranslation(JPH::Vec3(sphere->offset.x * safeScale.x, sphere->offset.y * safeScale.y, sphere->offset.z * safeScale.z));
                result.Get()->Draw(m_DebugRenderer, finalTransform, JPH::Vec3::sReplicate(1.0f), JPH::Color::sGreen, false, true);
            }
        }
        for (auto* cap : entity->GetModules<CapsuleColliderModule>()) {
            if (auto result = JPH::CapsuleShapeSettings(cap->halfHeight * safeScale.y, cap->radius * glm::max(safeScale.x, safeScale.z)).Create(); !result.HasError()) {
                JPH::Mat44 localOffset = JPH::Mat44::sTranslation(JPH::Vec3(cap->offset.x * safeScale.x, cap->offset.y * safeScale.y, cap->offset.z * safeScale.z));
                localOffset = localOffset * JPH::Mat44::sRotation(JPH::Quat::sRotation(cap->isHorizontal ? JPH::Vec3::sAxisZ() : JPH::Vec3::sAxisX(), glm::radians(90.0f)));
                result.Get()->Draw(m_DebugRenderer, joltTransform * localOffset, JPH::Vec3::sReplicate(1.0f), JPH::Color::sGreen, false, true);
            }
        }
    }
}

void PhysicsProcess::SetGravity(const glm::vec3& gravity) {
    if (m_physicsSystem) m_physicsSystem->SetGravity(JPH::Vec3(gravity.x, gravity.y, gravity.z));
}

void PhysicsProcess::Clear() {
    if (!m_physicsSystem) return;
    JPH::BodyInterface& bodyInterface = m_physicsSystem->GetBodyInterface();
    for (auto& [id, bodyID] : m_activeBodies) {
        bodyInterface.RemoveBody(bodyID);
        bodyInterface.DestroyBody(bodyID);
    }
    m_activeBodies.clear();
    m_bodyToEntity.clear();
}