#include "Stage.h"
#include "TransformModule.h"
#include <stdexcept>
#include <algorithm>

Entity* Stage::CreateEntity(const std::string& name) {
	EntityID id = mNextEntityId++;

	mEntities.emplace(id, Entity(id, name));
	Entity* newEntity = &mEntities.at(id);

	//every new entity gets a TransformModule
	newEntity->AddModule<TransformModule>();

	return newEntity;
}

Entity* Stage::GetEntity(EntityID id) {
	auto it = mEntities.find(id);
	if (it != mEntities.end())
		return &it->second;
	return nullptr;
}

std::vector<EntityID> Stage::GetRootEntities() const {
	std::vector<EntityID> roots;
	for (const auto& pair : mEntities) {
		if (pair.second.GetModule<TransformModule>()->Parent == INVALID_ENTITY_ID)
			roots.push_back(pair.first);
	}
	return roots;
}

void Stage::SetParent(EntityID childId, EntityID parentId) {
	Entity* child = GetEntity(childId);
	if (!child) return;

	auto childTransform = child->GetModule<TransformModule>();
	EntityID oldParentId = childTransform->Parent;

	if (oldParentId != INVALID_ENTITY_ID) {
		Entity* oldParent = GetEntity(oldParentId);
		if (oldParent) {
			auto oldParentTransform = oldParent->GetModule<TransformModule>();
			auto& childrenVec = oldParentTransform->children;
			childrenVec.erase(std::remove(childrenVec.begin(), childrenVec.end(), childId), childrenVec.end());
		}
	}

	if (parentId != INVALID_ENTITY_ID) {
		Entity* newParent = GetEntity(parentId);
		if (newParent) {
			auto newParentTransform = newParent->GetModule<TransformModule>();
			newParentTransform->children.push_back(childId);
		}
	}

	childTransform->Parent = parentId;
}