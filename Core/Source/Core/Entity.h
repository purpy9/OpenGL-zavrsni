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
	Entity(EntityID id, const std::string& name);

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

	EntityID GetId() const { return mID; }
	const std::string& GetName() const { return mName; }
	void SetName(std::string name);


private:
	EntityID mID;
	std::string mName;

	std::vector<std::unique_ptr<Module>> mModules;
	std::unordered_map<std::type_index, Module*> mModuleMap;
};


template<typename T, typename... Args>
T& Entity::AddModule(Args&&... args) {
	if (HasModule<T>()) {
		throw std::runtime_error("Entity already has a module of this type.");
	}

	std::unique_ptr<T> newModule = std::make_unique<T>(std::forward<Args>(args)...);
	newModule->entity = this;

	mModuleMap[std::type_index(typeid(T))] = newModule.get();
	mModules.push_back(std::move(newModule));

	return static_cast<T&>(*mModules.back());
}

template<typename T>
T* Entity::GetModule() {
	auto it = mModuleMap.find(std::type_index(typeid(T)));
	if (it != mModuleMap.end()) { return static_cast<T*>(it->second); }
	return nullptr;
}

template<typename T>
const T* Entity::GetModule() const {
	auto it = mModuleMap.find(std::type_index(typeid(T)));
	if (it != mModuleMap.end()) { return static_cast<const T*>(it->second); }
	return nullptr;
}

template<typename T>
bool Entity::HasModule() const { return mModuleMap.count(std::type_index(typeid(T))); }

template<typename T>
void Entity::RemoveModule() {
	auto mapIt = mModuleMap.find(std::type_index(typeid(T)));
	if (mapIt == mModuleMap.end()) {
		return; // Module doesn't exist, nothing to remove
	}

	Module* modulePtr = mapIt->second;

	// Remove from map
	mModuleMap.erase(mapIt);

	// Remove from vector
	mModules.erase(
		std::remove_if(mModules.begin(), mModules.end(),
			[modulePtr](const std::unique_ptr<Module>& mod) {
				return mod.get() == modulePtr;
			}),
		mModules.end()
	);
}

#endif