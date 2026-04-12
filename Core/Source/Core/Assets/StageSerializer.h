#ifndef STAGESERIALIZER_H
#define STAGESERIALIZER_H

#include "../Engine/Types.h"

#include <string>
#include <memory>

class Stage;
class AssetManager;
class Shader;

class StageSerializer {
public:
    static void Save(Stage& stage, const std::string& filepath);
    static void Load(Stage& stage, AssetManager& assetManager, const std::string& filepath, EntityID& pendingModelTracker);
};

#endif // STAGESERIALIZER_H