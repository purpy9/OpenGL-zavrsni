#ifndef ASSETMANAGER_H
#define ASSETMANAGER_H

#include "Asset.h"
#include "IAssetLoader.h"
#include "../Engine/EventBus.h"

#include <map>
#include <string>
#include <memory>
#include <vector>
#include <mutex>
#include <queue>

class AssetManager {
public:
	AssetManager(EventBus& eventBus);
	~AssetManager() = default;

	void registerLoader(std::unique_ptr<IAssetLoader> loader);
	void loadAsset(const std::string& path);

	void loadAssetAsync(const std::string& path);
	void Update();


private:
	std::string getFileExtension(const std::string& path);

	EventBus& mEventBus;
	std::map<std::string, IAssetLoader*> mLoaders;
	std::vector<std::unique_ptr<IAssetLoader>> mOwnedLoaders;

	std::mutex mCacheMutex;
	std::map<std::string, std::shared_ptr<Asset>> mAssetCache;

	struct PendingAsset {
		std::string extension;
		std::string standardizedPath;
		std::shared_ptr<Asset> asset;
	};

	std::mutex mQueueMutex;
	std::queue<PendingAsset> mPendingFinalization;
};

#endif