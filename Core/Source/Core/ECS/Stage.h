#ifndef STAGE_H
#define STAGE_H

#include "Entity.h"
#include <unordered_map>
#include <memory>
#include <vector>
#include <string>

class Stage {
public:
	Entity* CreateEntity(const std::string& name = "Entity");
	Entity* GetEntity(EntityID id);

	bool HasEntity(EntityID id) const { return mEntities.find(id) != mEntities.end(); }

	void DeleteEntity(EntityID id);

	void Clear();

	void SetParent(EntityID childId, EntityID parentId);

	std::vector<EntityID> GetRootEntities() const;

	const std::unordered_map<EntityID, std::unique_ptr<Entity>>& GetEntities() const;
	std::unordered_map<EntityID, std::unique_ptr<Entity>>& GetEntities();

private:
	std::unordered_map<EntityID, std::unique_ptr<Entity>> mEntities;
	EntityID mNextEntityId = 1;
};

#endif