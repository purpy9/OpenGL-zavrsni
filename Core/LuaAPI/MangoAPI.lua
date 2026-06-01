---@diagnostic disable: missing-return
-- MangoAPI.lua
-- EmmyLua type definitions for Mango Engine C++ bindings.

--------------------------------------------------------------------------------
-- MATH & VECTORS
--------------------------------------------------------------------------------

---@class Vector2
---@field x number
---@field y number
Vector2 = {}
---@param x number
---@param y number
---@return Vector2
function Vector2.new(x, y) end

---@class Vector3
---@field x number
---@field y number
---@field z number
Vector3 = {}
---@param x number
---@param y number
---@param z number
---@return Vector3
function Vector3.new(x, y, z) end

--------------------------------------------------------------------------------
-- ENUMS
--------------------------------------------------------------------------------

---@class Key
---@field W integer
---@field A integer
---@field S integer
---@field D integer
---@field Space integer
---@field Escape integer
Key = {}

---@class MotionType
---@field Static integer
---@field Kinematic integer
---@field Dynamic integer
MotionType = {}

---@class LightType
---@field Directional integer
---@field Point integer
---@field Spot integer
LightType = {}

--------------------------------------------------------------------------------
-- COMPONENTS
--------------------------------------------------------------------------------

---@class Transform
---@field position Vector3
---@field scale Vector3
---@field rotation Vector3 (Euler angles in degrees)
Transform = {}

---@class RigidBody
---@field mass number
---@field friction number
---@field restitution number
---@field velocity Vector3
---@field appliedForce Vector3
---@field motionType integer
---@field useCCD boolean
RigidBody = {}

---@return Vector3
function RigidBody:GetVelocity() end
---@param force Vector3
function RigidBody:AddForce(force) end
---@param impulse Vector3
function RigidBody:AddImpulse(impulse) end
---@param vel Vector3
function RigidBody:SetVelocity(vel) end

---@class BoxCollider
---@field offset Vector3
---@field halfExtents Vector3
---@field isTrigger boolean
BoxCollider = {}

---@class SphereCollider
---@field offset Vector3
---@field radius number
---@field isTrigger boolean
SphereCollider = {}

---@class CapsuleCollider
---@field offset Vector3
---@field radius number
---@field halfHeight number
---@field isHorizontal boolean
---@field isTrigger boolean
CapsuleCollider = {}

---@class Light
---@field type integer (Uses LightType enum)
---@field color Vector3
---@field intensity number
---@field enabled boolean
---@field castShadows boolean
---@field radius number
Light = {}

---@class Camera
---@field fov number
---@field nearPlane number
---@field farPlane number
---@field isPrimary boolean
Camera = {}

---@class AudioSource
---@field volume number
---@field pitch number
---@field loop boolean
---@field playOnAwake boolean
---@field isSpatial boolean
AudioSource = {}

--------------------------------------------------------------------------------
-- ENTITY API
--------------------------------------------------------------------------------

---@class Entity
Entity = {}

---Returns the numeric ECS ID of this entity.
---@return integer
function Entity:GetID() end

---Returns the string name of this entity.
---@return string
function Entity:GetName() end

---Finds an entity in the current stage by its name.
---@param name string
---@return Entity
function Entity:Find(name) end

---@return Transform
function Entity:GetTransform() end
---@return RigidBody
function Entity:GetRigidBody() end
---@return BoxCollider
function Entity:GetBoxCollider() end
---@return SphereCollider
function Entity:GetSphereCollider() end
---@return CapsuleCollider
function Entity:GetCapsuleCollider() end
---@return Light
function Entity:GetLight() end
---@return Camera
function Entity:GetCamera() end
---@return AudioSource
function Entity:GetAudioSource() end

--------------------------------------------------------------------------------
-- GLOBAL SYSTEMS
--------------------------------------------------------------------------------

---@param message string
function Log(message) end

---@class TimeTable
---@field GetElapsed fun(): number
Time = {}

---@class InputTable
---@field IsKeyPressed fun(keycode: integer): boolean
Input = {}