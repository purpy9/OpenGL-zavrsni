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
#include <unordered_map>
#include <typeindex>
#include <stdexcept>
#include <algorithm>

class Entity {
public:
	Entity(EntityID id, const std::string& name)
		: m_ID(id), m_Name(name) {}

	Entity(const Entity&) = delete;
	Entity& operator=(const Entity&) = delete;

	Entity(Entity&&) = default;
	Entity& operator=(Entity&&) = default;

	~Entity() = default;

	template<typename T, typename... Args>
	T& AddModule(Args&&... args);

	template<typename T>
	T* GetModule();

	template<typename T>
	const T* GetModule() const;

	template<typename T>
	bool HasModule() const;

	template<typename T>
	void RemoveModule();

	EntityID GetId() const { return m_ID; }
	const std::string& GetName() const { return m_Name; }
	void SetName(std::string name) { m_Name = name; }


private:
	EntityID m_ID;
	std::string m_Name;

	std::vector<std::unique_ptr<Module>> m_Modules;
	std::unordered_map<std::type_index, Module*> m_ModuleMap;
};


template<typename T, typename... Args>
T& Entity::AddModule(Args&&... args) {
	if (HasModule<T>()) {
		throw std::runtime_error("Entity already has a module of this type.");
	}

	std::unique_ptr<T> newModule = std::make_unique<T>(std::forward<Args>(args)...);
	newModule->entity = this;

	m_ModuleMap[std::type_index(typeid(T))] = newModule.get();
	m_Modules.push_back(std::move(newModule));

	return static_cast<T&>(*m_Modules.back());
}

template<typename T>
T* Entity::GetModule() {
	auto it = m_ModuleMap.find(std::type_index(typeid(T)));
	if (it != m_ModuleMap.end()) { return static_cast<T*>(it->second); }
	return nullptr;
}

template<typename T>
const T* Entity::GetModule() const {
	auto it = m_ModuleMap.find(std::type_index(typeid(T)));
	if (it != m_ModuleMap.end()) { return static_cast<const T*>(it->second); }
	return nullptr;
}

template<typename T>
bool Entity::HasModule() const { return m_ModuleMap.count(std::type_index(typeid(T))); }

template<typename T>
void Entity::RemoveModule() {
	auto mapIt = m_ModuleMap.find(std::type_index(typeid(T)));
	if (mapIt == m_ModuleMap.end()) {
		return; // Module doesn't exist, nothing to remove
	}

	Module* modulePtr = mapIt->second;

	// Remove from map
	m_ModuleMap.erase(mapIt);

	// Remove from vector
	m_Modules.erase(
		std::remove_if(m_Modules.begin(), m_Modules.end(),
			[modulePtr](const std::unique_ptr<Module>& mod) {
				return mod.get() == modulePtr;
			}),
		m_Modules.end()
	);
}

#endif