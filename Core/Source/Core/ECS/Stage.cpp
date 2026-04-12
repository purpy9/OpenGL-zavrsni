#include "Stage.h"
#include "TransformModule.h"

#include <stdexcept>
#include <algorithm>

Entity* Stage::CreateEntity(const std::string& name) {
	EntityID id = mNextEntityId++;

	auto newEntity = std::make_unique<Entity>(id, name);

	Entity* newPtr = newEntity.get();

	mEntities[id] = std::move(newEntity);

	newPtr->AddModule<TransformModule>();

	return newPtr;
}

Entity* Stage::GetEntity(EntityID id) {
	auto it = mEntities.find(id);
	if (it != mEntities.end()) { return it->second.get(); }
	return nullptr;
}

void Stage::DeleteEntity(EntityID id) {
	Entity* entity = GetEntity(id);
	if (!entity) return;

	auto transform = entity->GetModule<TransformModule>();

	std::vector<EntityID> childrenCopy = transform->Children;

	//recursively deleting all children
	for (EntityID childId : childrenCopy) {
		DeleteEntity(childId);
	}

	//detach from parent
	if (transform->Parent != INVALID_ENTITY_ID) {
		Entity* parent = GetEntity(transform->Parent);
		if (parent) {
			auto parentTransform = parent->GetModule<TransformModule>();
			auto& parentChildren = parentTransform->Children;

			parentChildren.erase(std::remove(parentChildren.begin(), parentChildren.end(), id), parentChildren.end());
		}
	}

	//erase itself
	mEntities.erase(id);
}

void Stage::Clear() {
	// 1. Wipe all entities
	mEntities.clear();
	// 2. Reset the ID generator
	mNextEntityId = 1;
}

bool isChild(Stage& stage, EntityID potentialChild, EntityID potentialParent) {
	if (potentialChild == potentialParent) return true;

	Entity* childEntity = stage.GetEntity(potentialChild);
	if (!childEntity) return false;

	auto childTransform = childEntity->GetModule<TransformModule>();
	EntityID parentId = childTransform->Parent;

	if (parentId == INVALID_ENTITY_ID) return false;

	return isChild(stage, parentId, potentialParent);
}

void Stage::SetParent(EntityID childId, EntityID parentId) {
	if (childId == parentId) return;
	if (parentId != INVALID_ENTITY_ID && isChild(*this, parentId, childId)) return;

	Entity* child = GetEntity(childId);
	if (!child) return;

	auto childTransform = child->GetModule<TransformModule>();
	EntityID oldParentId = childTransform->Parent;

	if (oldParentId != INVALID_ENTITY_ID) {
		Entity* oldParent = GetEntity(oldParentId);
		if (oldParent) {
			auto oldParentTransform = oldParent->GetModule<TransformModule>();
			auto& childrenVec = oldParentTransform->Children;
			childrenVec.erase(std::remove(childrenVec.begin(), childrenVec.end(), childId), childrenVec.end());
		}
	}

	if (parentId != INVALID_ENTITY_ID) {
		Entity* newParent = GetEntity(parentId);
		if (newParent) {
			auto newParentTransform = newParent->GetModule<TransformModule>();
			newParentTransform->Children.push_back(childId);
		}
	}

	childTransform->Parent = parentId;
}

std::vector<EntityID> Stage::GetRootEntities() const {
	std::vector<EntityID> roots;
	for (const auto& pair : mEntities) {
		if (pair.second->GetModule<TransformModule>()->Parent == INVALID_ENTITY_ID)
			roots.push_back(pair.first);
	}
	return roots;
}

const std::unordered_map<EntityID, std::unique_ptr<Entity>>& Stage::GetEntities() const { return mEntities; }

std::unordered_map<EntityID, std::unique_ptr<Entity>>& Stage::GetEntities() { return mEntities; }