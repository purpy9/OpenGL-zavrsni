local speed = 10.0

---@type Transform
local transform = nil

---@param entity Entity
function OnStart(entity)
    Log("Player Spawned!")
    
    transform = entity:GetTransform()
    
    if transform == nil then
        Log("WARNING: Player is missing a Transform module!")
    end
end

---@param deltaTime number
---@param entity Entity
function OnUpdate(deltaTime, entity)
    if transform == nil then return end

    -- Z is UP. Therefore, X is Left/Right, and Y is Forward/Backward.
    local velX, velY = 0, 0

    -- Forward/Backward (Y-Axis)
    -- If W still moves you backward after this, just swap the + and - here!
    if Input.IsKeyPressed(Key.W) then velY = speed * deltaTime end
    if Input.IsKeyPressed(Key.S) then velY = -speed * deltaTime end
    
    -- Left/Right (X-Axis)
    if Input.IsKeyPressed(Key.A) then velX = -speed * deltaTime end
    if Input.IsKeyPressed(Key.D) then velX = speed * deltaTime end

    -- Apply X to X, Y to Y, and leave Z (Height) alone!
    local currentPos = transform.position
    transform.position = Vector3.new(currentPos.x + velX, currentPos.y + velY, currentPos.z)
end