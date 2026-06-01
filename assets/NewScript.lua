<<<<<<< HEAD
-- player_controller.lua

local MOVE_SPEED = 3.0
local JUMP_FORCE = 6.0

---@type Transform
local transform = nil
=======
local maxSpeed = 8.0
local acceleration = 10.0
local friction = 8.0
local jumpForce = 10.0

>>>>>>> dc61a2578fbc1ce3021a55b061a7d30824492db3
---@type RigidBody
local rb = nil

function OnStart(entity)
<<<<<<< HEAD
    transform = entity:GetTransform()
    rb        = entity:GetRigidBody()

    if rb == nil then
        Log("PlayerController ERROR: no RigidBody on this entity.")
        return
=======
    rb = entity:GetRigidbody()
    if rb == nil then
        Log("WARNING: Player is missing a RigidBody module!")
>>>>>>> dc61a2578fbc1ce3021a55b061a7d30824492db3
    end
    Log("Player ready.")
end

function OnUpdate(deltaTime, entity)
    if rb == nil then return end

<<<<<<< HEAD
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
=======
    -- 1. Get raw input
    local inputDir = Vector3.new(0, 0, 0)
    if Input.IsKeyPressed(Key.W) then inputDir.y = 1 end
    if Input.IsKeyPressed(Key.S) then inputDir.y = -1 end
    if Input.IsKeyPressed(Key.A) then inputDir.x = -1 end
    if Input.IsKeyPressed(Key.D) then inputDir.x = 1 end

    -- 2. Normalize input to prevent diagonal speed boosting
    inputDir = inputDir:Normalized()

    -- 3. Calculate target speeds
    local targetVelX = inputDir.x * maxSpeed
    local targetVelY = inputDir.y * maxSpeed

    -- 4. Apply smooth acceleration & friction to X and Y
    local currentVel = rb.velocity
    local newX, newY = 0, 0

    if inputDir:Length() > 0.1 then
        -- Accelerating
        newX = currentVel.x + (targetVelX - currentVel.x) * acceleration * deltaTime
        newY = currentVel.y + (targetVelY - currentVel.y) * acceleration * deltaTime
    else
        -- Stopping (Friction)
        newX = currentVel.x + (0 - currentVel.x) * 2 * friction * deltaTime
        newY = currentVel.y + (0 - currentVel.y) * 2 * friction * deltaTime
    end

    -- 5. Jump Logic (Keep Z untouched unless jumping!)
    local newZ = currentVel.z
    
    -- Only allow jump if the Z velocity is basically 0 (meaning we are on the ground)
    if Input.IsKeyPressed(Key.Space) and math.abs(newZ) < 0.1 then
        newZ = jumpForce
    end

    -- 6. Apply back to Physics Engine
    rb.velocity = Vector3.new(newX, newY, newZ)
>>>>>>> dc61a2578fbc1ce3021a55b061a7d30824492db3
end