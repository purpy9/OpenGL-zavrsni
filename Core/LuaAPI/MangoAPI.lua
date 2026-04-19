---@diagnostic disable: missing-return
-- MangoAPI.lua
-- EmmyLua type definitions for all C++ bindings exposed via ScriptGlue.
-- This file is NEVER executed at runtime — it exists solely for IDE autocomplete.
-- Keep this in sync with ScriptGlue.cpp whenever you add new bindings.

--------------------------------------------------------------------------------
-- Vector3
--------------------------------------------------------------------------------

---@class Vector3
---@field x number
---@field y number
---@field z number
local Vector3 = {}

---Creates a new Vector3.
---@param x number
---@param y number
---@param z number
---@return Vector3
function Vector3.new(x, y, z) end


--------------------------------------------------------------------------------
-- Entity
-- Wraps LuaEntity (see LuaEntity.h). Every script receives 'self' as an Entity.
--------------------------------------------------------------------------------

---@class Entity
local Entity = {}

---Returns the numeric ECS ID of this entity.
---@return integer
function Entity:GetID() end

---Moves the entity to the given world-space position.
---@param x number
---@param y number
---@param z number
function Entity:SetPosition(x, y, z) end

---Returns the entity's current world-space position.
---@return Vector3
function Entity:GetPosition() end

---Sets the entity's Euler rotation (in degrees or radians — match your TransformModule convention).
---@param x number
---@param y number
---@param z number
function Entity:SetRotation(x, y, z) end

---Directly sets the rigidbody's linear velocity, overwriting any existing velocity.
---Requires the entity to have a RigidBodyModule.
---@param x number
---@param y number
---@param z number
function Entity:SetVelocity(x, y, z) end

---Adds an impulse/force to the rigidbody's accumulated force for this frame.
---Requires the entity to have a RigidBodyModule.
---@param x number
---@param y number
---@param z number
function Entity:AddForce(x, y, z) end

---Searches the current stage for an entity with the given name.
---Returns an Entity handle, or an invalid entity if not found.
---@param name string
---@return Entity
function Entity:FindEntityByName(name) end


--------------------------------------------------------------------------------
-- Time  (global table)
--------------------------------------------------------------------------------

---@class TimeTable
---Returns the number of seconds elapsed since the engine started (wraps glfwGetTime).
---@field GetElapsed fun(): number
Time = {}


--------------------------------------------------------------------------------
-- Input  (global table)
--------------------------------------------------------------------------------

---@class InputTable
---Returns true if the given GLFW key is currently held down.
---@field IsKeyPressed fun(keycode: integer): boolean
Input = {}


--------------------------------------------------------------------------------
-- Key  (enum table — maps friendly names to GLFW key codes)
--------------------------------------------------------------------------------

---@class KeyEnum
---@field W       integer
---@field A       integer
---@field S       integer
---@field D       integer
---@field Space   integer
---@field Escape  integer
Key = {}


--------------------------------------------------------------------------------
-- Log  (global function)
--------------------------------------------------------------------------------

---Prints a message to the Mango engine console (prefixed with [Lua]).
---@param message string
function Log(message) end