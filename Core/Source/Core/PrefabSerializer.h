#ifndef PREFAB_SERIALIZER_H
#define PREFAB_SERIALIZER_H

#include <string>
#include <memory>
#include "Types.h"

class Stage;
class Entity;
class AssetManager;
class Shader;

class PrefabSerializer {
public:
	static void Save(Entity* entity, const std::string& filepath);

	static EntityID Load(Stage& stage, AssetManager& assetManager, std::shared_ptr<Shader> mainShader,
		const std::string& filepath, EntityID& pendingModelTracker);
};

#endif // !PREFAB_SERIALIZER_H
