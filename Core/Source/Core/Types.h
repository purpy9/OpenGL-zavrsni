#ifndef TYPES_H
#define TYPES_H

#include <cstdint>

//unique identifier for an entity
using EntityID = uint32_t;

//a constant representing invalid/null entity ID
const EntityID INVALID_ENTITY_ID = 0;

//unique identifier for module/component types
using ComponentTypeID = size_t;

inline ComponentTypeID GetUniqueComponentID() {
	static ComponentTypeID lastID = 0;
	return lastID++;
}

template <typename T>
inline ComponentTypeID GetComponentID() {
	static ComponentTypeID typeID = GetUniqueComponentID();
	return typeID;
}

#endif // !TYPES_H