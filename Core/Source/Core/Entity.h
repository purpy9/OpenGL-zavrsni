#ifndef ENTITY_H
#define ENTITY_H

#include "Types.h"
#include "Module.h"
#include "TransformModule.h"
#include "RigidBodyModule.h"
#include "ColliderModule.h"
#include <string>
#include <vector>
#include <memory>
#include <unordered_map> // Contains multimap
#include <stdexcept>
#include <algorithm>

class Entity {
public:
    Entity(EntityID id, const std::string& name) : m_ID(id), m_Name(name) {}
    Entity(const Entity&) = delete;
    Entity& operator=(const Entity&) = delete;
    Entity(Entity&&) = default;
    Entity& operator=(Entity&&) = default;
    ~Entity() = default;

    template<typename T, typename... Args>
    T& AddModule(Args&&... args);

    // Gets the FIRST module of this type (Used for singletons like Transform)
    template<typename T>
    T* GetModule();

    // Gets ALL modules of this type (Used for multiple lights, colliders, etc.)
    template<typename T>
    std::vector<T*> GetModules();

    template<typename T>
    bool HasModule() const;

    // Removes a SPECIFIC instance of a module (Needed for the UI)
    void RemoveModuleInstance(Module* moduleToRemove);

    EntityID GetId() const { return m_ID; }
    const std::string& GetName() const { return m_Name; }
    void SetName(std::string name) { m_Name = name; }

private:
    EntityID m_ID;
    std::string m_Name;

    std::vector<std::unique_ptr<Module>> m_Modules;

    // CHANGED: Now a multimap to allow multiple components of the same type
    std::unordered_multimap<ComponentTypeID, Module*> m_ModuleMap;
};

template<typename T, typename... Args>
T& Entity::AddModule(Args&&... args) {
    // 1. SINGLETON CHECK: Prevent multiple Transforms and RigidBodies
    if constexpr (std::is_same_v<T, TransformModule> || std::is_same_v<T, RigidBodyModule>) {
        if (HasModule<T>()) {
            throw std::runtime_error("Entity already has a singleton module of this type.");
        }
    }

    std::unique_ptr<T> newModule = std::make_unique<T>(std::forward<Args>(args)...);
    newModule->entity = this;

    ComponentTypeID typeID = GetComponentID<T>();
    m_ModuleMap.insert({ typeID, newModule.get() }); // insert into multimap
    m_Modules.push_back(std::move(newModule));

    return static_cast<T&>(*m_Modules.back());
}

template<typename T>
T* Entity::GetModule() {
    ComponentTypeID typeID = GetComponentID<T>();
    auto it = m_ModuleMap.find(typeID);
    if (it != m_ModuleMap.end()) { return static_cast<T*>(it->second); }
    return nullptr;
}

// NEW: Retrieves a vector of all modules of a specific type
template<typename T>
std::vector<T*> Entity::GetModules() {
    ComponentTypeID typeID = GetComponentID<T>();
    auto range = m_ModuleMap.equal_range(typeID);
    std::vector<T*> result;
    for (auto it = range.first; it != range.second; ++it) {
        result.push_back(static_cast<T*>(it->second));
    }
    return result;
}

template<typename T>
bool Entity::HasModule() const {
    return m_ModuleMap.count(GetComponentID<T>()) > 0;
}

// NEW: Removes exactly one specific module (Crucial when you have 3 lights and delete the 2nd one)
inline void Entity::RemoveModuleInstance(Module* moduleToRemove) {
    if (!moduleToRemove) return;

    // Remove from multimap
    for (auto it = m_ModuleMap.begin(); it != m_ModuleMap.end(); ++it) {
        if (it->second == moduleToRemove) {
            m_ModuleMap.erase(it);
            break;
        }
    }

    // Remove from unique_ptr list
    m_Modules.erase(
        std::remove_if(m_Modules.begin(), m_Modules.end(),
            [moduleToRemove](const std::unique_ptr<Module>& mod) {
                return mod.get() == moduleToRemove;
            }),
        m_Modules.end()
    );
}

#endif // !ENTITY_H