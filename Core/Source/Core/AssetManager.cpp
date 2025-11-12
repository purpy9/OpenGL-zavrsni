#include <iostream>
#include <filesystem>
#include "AssetManager.h"

namespace fs = std::filesystem;

AssetManager::AssetManager(EventBus& eventBus) : mEventBus(eventBus) {}

void AssetManager::registerLoader(std::unique_ptr<IAssetLoader> loader) {
	for (const char* ext : loader->getSupportedExtensions()) {
		std::string extStr(ext);
		if (mLoaders.find(extStr) != mLoaders.end()) {
			std::cerr << "Warning: Loader for extension '" << extStr << "' is being overwritten." << std::endl;
		}
		mLoaders[extStr] = loader.get();
	}
	mOwnedLoaders.push_back(std::move(loader));
}

void AssetManager::loadAsset(const std::string& path) {
	// Normalize path to canonical form for better caching
	std::string canonicalPath = path;
	try {
		if (fs::exists(path)) {
			canonicalPath = fs::canonical(path).string();
		}
	}
	catch (const fs::filesystem_error& e) {
		std::cerr << "Warning: Could not canonicalize path '" << path << "': " << e.what() << std::endl;
	}

	// Check cache using canonical path
	if (mAssetCache.count(canonicalPath)) {
		std::cout << "Asset '" << canonicalPath << "' found in cache. Publishing existing data." << std::endl;
		auto asset = mAssetCache[canonicalPath];

		if (auto model = std::dynamic_pointer_cast<ModelAsset>(asset)) {
			mEventBus.Publish(AssetLoadedEvent<ModelAsset>{model});
		}
		else if (auto texture = std::dynamic_pointer_cast<TextureAsset>(asset)) {
			mEventBus.Publish(AssetLoadedEvent<TextureAsset>{texture});
		}
		else if (auto sound = std::dynamic_pointer_cast<SoundAsset>(asset)) {
			mEventBus.Publish(AssetLoadedEvent<SoundAsset>{sound});
		}
		return;
	}

	std::string extension = getFileExtension(path);
	if (mLoaders.count(extension)) {
		std::shared_ptr<Asset> asset = mLoaders[extension]->load(path);
		if (asset) {
			// Cache with canonical path
			mAssetCache[canonicalPath] = asset;

			if (auto model = std::dynamic_pointer_cast<ModelAsset>(asset)) {
				mEventBus.Publish(AssetLoadedEvent<ModelAsset>{model});
			}
			else if (auto texture = std::dynamic_pointer_cast<TextureAsset>(asset)) {
				mEventBus.Publish(AssetLoadedEvent<TextureAsset>{texture});
			}
			else if (auto sound = std::dynamic_pointer_cast<SoundAsset>(asset)) {
				mEventBus.Publish(AssetLoadedEvent<SoundAsset>{sound});
			}
		}
		else {
			std::cerr << "Loader failed to load asset: " << path << std::endl;
		}
	}
	else {
		std::cerr << "No loader registered for file type: '" << extension << "'" << std::endl;
	}
}

std::string AssetManager::getFileExtension(const std::string& path) {
	std::string ext = std::filesystem::path(path).extension().string();
	return ext.empty() ? "" : ext.substr(1);
}