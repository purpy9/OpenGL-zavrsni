-- spin_cube.lua
speed = 2.0
time = 0.0

function OnStart(entity)
    print("Script started on entity ID: " .. entity:GetID())
end

function OnUpdate(deltaTime, entity)
    time = time + deltaTime
    
    -- Let's make the cube oscillate up and down
    local currentPos = entity:GetPosition()
    currentPos.x = math.cos(time * speed) * 2.0
    currentPos.y = math.sin(time * speed) * 2.0
    
    entity:SetPosition(currentPos.x, currentPos.y, currentPos.z)
end