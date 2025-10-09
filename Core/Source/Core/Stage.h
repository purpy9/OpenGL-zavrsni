#ifndef STAGE_H
#define STAGE_H

#include "Entity.h"
#include <unordered_map>
#include <vector>
#include <string>

class Stage {
public:
	Entity* CreateEntity(const std::string& name = "Entity");
	Entity* GetEntity(EntityID id);

	void DeleteEntity(EntityID id);

	void SetParent(EntityID childId, EntityID parentId);

	std::vector<EntityID> GetRootEntities() const;
	std::unordered_map<EntityID, Entity>& GetEntities() { return mEntities; }


private:
	std::unordered_map<EntityID, Entity> mEntities;
	EntityID mNextEntityId = 1;
};

#endif