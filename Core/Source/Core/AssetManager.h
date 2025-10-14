#ifndef ASSETMANAGER_H
#define ASSETMANAGER_H

#include <map>
#include <string>
#include <memory>
#include <vector>
#include "EventBus.h"
#include "IAssetLoader.h"
#include "Asset.h"

class AssetManager {
public:
	AssetManager(EventBus& eventBus);
	~AssetManager() = default;

	void registerLoader(std::unique_ptr<IAssetLoader> loader);
	void loadAsset(const std::string& path);


private:
	std::string getFileExtension(const std::string& path);

	EventBus& mEventBus;
	std::map<std::string, IAssetLoader*> mLoaders;
	std::vector<std::unique_ptr<IAssetLoader>> mOwnedLoaders;
	std::map<std::string, std::shared_ptr<Asset>> mAssetCache;
};

#endif