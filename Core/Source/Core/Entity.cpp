#include "Entity.h"

Entity::Entity(EntityID id, const std::string& name)
	: mID(id), mName(name) {}

void Entity::SetName(std::string name) {
	mName = name;
}