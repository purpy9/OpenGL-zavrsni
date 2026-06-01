-- player_controller.lua

local MOVE_SPEED = 3.0
local JUMP_FORCE = 6.0

---@type Transform
local transform = nil
---@type RigidBody
local rb = nil

---@param entity Entity
function OnStart(entity)
    transform = entity:GetTransform()
    rb        = entity:GetRigidBody()

    if rb == nil then
        Log("PlayerController ERROR: no RigidBody on this entity.")
        return
    end
    Log("Player ready.")
end

---@param deltaTime number
---@param entity Entity
function OnUpdate(deltaTime, entity)
    if rb == nil then return end

    -- ------------------------------------------------
    -- HORIZONTAL MOVEMENT
    -- ------------------------------------------------
    local vel = rb:GetVelocity()   -- explicit getter, no chain access

    local vx = vel.x
    local vy = vel.y

    if Input.IsKeyPressed(Key.W) then vy =  MOVE_SPEED end
    if Input.IsKeyPressed(Key.S) then vy = -MOVE_SPEED end
    if Input.IsKeyPressed(Key.A) then vx = -MOVE_SPEED end
    if Input.IsKeyPressed(Key.D) then vx =  MOVE_SPEED end

    -- Preserve Z (vertical) velocity so gravity and jump aren't cancelled
    rb:SetVelocity(Vector3.new(vx, vy, vel.z))

    if Input.IsKeyPressed(Key.Space) then
        rb:SetVelocity(Vector3.new(vx, vy, JUMP_FORCE))
    end
end