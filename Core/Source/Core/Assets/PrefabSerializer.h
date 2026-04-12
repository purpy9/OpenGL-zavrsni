#ifndef PREFAB_SERIALIZER_H
#define PREFAB_SERIALIZER_H

#include "../Engine/Types.h"

#include <string>
#include <memory>

class Stage;
class Entity;
class AssetManager;

class PrefabSerializer {
public:
	static void Save(Entity* entity, const std::string& filepath);

	static EntityID Load(Stage& stage, AssetManager& assetManager, 
		const std::string& filepath, EntityID& pendingModelTracker);
};

#endif // !PREFAB_SERIALIZER_H