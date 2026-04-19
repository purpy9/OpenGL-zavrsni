local speed = 10.0

---@type Transform
local transform = nil

---@param entity Entity
function OnStart(entity)
    Log("Player Spawned!")
    
    -- Cache the Transform pointer ONCE
    transform = entity:GetTransform()
    
    if transform == nil then
        Log("WARNING: Player is missing a Transform module!")
    end
end

---@param deltaTime number
---@param entity Entity
function OnUpdate(deltaTime, entity)
    if transform == nil then return end

    -- Input Movement!
    local velX, velZ = 0, 0

    if Input.IsKeyPressed(Key.W) then velZ = -speed * deltaTime end
    if Input.IsKeyPressed(Key.S) then velZ = speed * deltaTime end
    if Input.IsKeyPressed(Key.A) then velX = -speed * deltaTime end
    if Input.IsKeyPressed(Key.D) then velX = speed * deltaTime end

    -- Get current position, add velocity, and assign it back using .new()
    local currentPos = transform.position
    transform.position = Vector3.new(currentPos.x + velX, currentPos.y - velZ, currentPos.z)
end