#ifndef LUAENTITY_H
#define LUAENTITY_H

#include "../ECS/Stage.h"
 #include "../Engine/Types.h"

class LuaEntity {
private:
    EntityID m_ID;
    Stage* m_Stage;

public:
    LuaEntity(EntityID id, Stage* stage) : m_ID(id), m_Stage(stage) {}

    // Getters for the backend to use
    EntityID GetID() const { return m_ID; }
    Stage* GetStage() const { return m_Stage; }

    // Quick validation check
    bool IsValid() const { return m_Stage != nullptr && m_Stage->HasEntity(m_ID); }
};

#endif // !LUAENTITY_H