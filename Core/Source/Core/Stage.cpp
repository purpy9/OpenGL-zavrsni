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

void Stage::DeleteEntity(EntityID id) {
	Entity* entity = GetEntity(id);
	if (!entity) return;

	auto transform = entity->GetModule<TransformModule>();

	std::vector<EntityID> childrenCopy = transform->children;

	//recursively deleting all children
	for (EntityID childId : childrenCopy) {
		DeleteEntity(childId);
	}

	//detach from parent
	if (transform->Parent != INVALID_ENTITY_ID) {
		Entity* parent = GetEntity(transform->Parent);
		if (parent) {
			auto parentTransform = parent->GetModule<TransformModule>();
			auto& parentChildren = parentTransform->children;

			parentChildren.erase(std::remove(parentChildren.begin(), parentChildren.end(), id), parentChildren.end());
		}
	}

	//erase itself
	mEntities.erase(id);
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

std::vector<EntityID> Stage::GetRootEntities() const {
	std::vector<EntityID> roots;
	for (const auto& pair : mEntities) {
		if (pair.second.GetModule<TransformModule>()->Parent == INVALID_ENTITY_ID)
			roots.push_back(pair.first);
	}
	return roots;
}
