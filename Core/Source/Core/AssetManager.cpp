#include <iostream>
#include <filesystem>
#include <algorithm>
#include "AssetManager.h"
#include "ModelAsset.h"
#include "TextureAsset.h"
#include "SoundAsset.h"
#include "AssetEvents.h"
#include "System/JobSystem.h"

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

void AssetManager::loadAssetAsync(const std::string& path) {
	std::string canonicalPath = path;
	try {
		if (fs::exists(path)) canonicalPath = fs::canonical(path).string();
	}
	catch (const fs::filesystem_error& e) {
		std::cerr << "Warning: Could not canonicalize path '" << path << "': " << e.what() << std::endl;
	}

	{
		std::lock_guard<std::mutex> lock(mCacheMutex);
		if (mAssetCache.count(canonicalPath)) {
			// FIX: IT IS ALREADY IN THE CACHE! (e.g. from the startup preloader)
			auto cachedAsset = mAssetCache[canonicalPath];

			if (cachedAsset != nullptr) {
				// Instantly fire the event so the Properties Panel receives the cached model!
				if (auto model = std::dynamic_pointer_cast<ModelAsset>(cachedAsset)) {
					mEventBus.Publish(AssetLoadedEvent<ModelAsset>{model});
				}
				else if (auto texture = std::dynamic_pointer_cast<TextureAsset>(cachedAsset)) {
					mEventBus.Publish(AssetLoadedEvent<TextureAsset>{texture});
				}
				else if (auto sound = std::dynamic_pointer_cast<SoundAsset>(cachedAsset)) {
					mEventBus.Publish(AssetLoadedEvent<SoundAsset>{sound});
				}
			}
			// Stop here, we don't need to load it again. (If it's nullptr, it's currently loading on another thread).
			return;
		}

		mAssetCache[canonicalPath] = nullptr; // Mark as "Currently Loading"
	}

	std::string extension = getFileExtension(path);
	if (!mLoaders.count(extension)) {
		std::cerr << "No loader registered for file type: '" << extension << "'\n";
		return;
	}

	Mango::JobSystem::Execute([this, canonicalPath, path, extension]() {
		std::shared_ptr<Asset> asset = mLoaders.at(extension)->load(path);

		if (asset) {
			std::lock_guard<std::mutex> lock(mQueueMutex);
			mPendingFinalization.push(PendingAsset{ extension, canonicalPath, asset });
		}
		else {
			std::cerr << "Loader failed to parse asset: " << path << std::endl;

			std::lock_guard<std::mutex> lock(mCacheMutex);
			mAssetCache.erase(canonicalPath);
		}
		});
}

void AssetManager::Update() {
	int uploadsAllowedThisFrame = 5;

	while (uploadsAllowedThisFrame > 0) {
		PendingAsset item;

		// Only lock the queue while popping to avoid blocking the worker threads!
		{
			std::lock_guard<std::mutex> lock(mQueueMutex);
			if (mPendingFinalization.empty()) {
				break;
			}
			item = mPendingFinalization.front();
			mPendingFinalization.pop();
		}

		uploadsAllowedThisFrame--;

		// Finalize (Upload to GPU) on the Main Thread
		bool success = mLoaders[item.extension]->finalize(item.asset);

		if (success) {
			// Fully cache it
			{
				std::lock_guard<std::mutex> cacheLock(mCacheMutex);
				mAssetCache[item.canonicalPath] = item.asset;
			}

			// ---> MISSING EVENT PUBLISHING RESTORED HERE <---
			// Notify the rest of the engine that the asset is ready!
			if (auto model = std::dynamic_pointer_cast<ModelAsset>(item.asset)) {
				mEventBus.Publish(AssetLoadedEvent<ModelAsset>{model});
			}
			else if (auto texture = std::dynamic_pointer_cast<TextureAsset>(item.asset)) {
				mEventBus.Publish(AssetLoadedEvent<TextureAsset>{texture});
			}
			else if (auto sound = std::dynamic_pointer_cast<SoundAsset>(item.asset)) {
				mEventBus.Publish(AssetLoadedEvent<SoundAsset>{sound});
			}
		}
	}
}

void AssetManager::loadAsset(const std::string& path) {
	loadAssetAsync(path);
	/*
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
	*/
}

std::string AssetManager::getFileExtension(const std::string& path) {
	std::string ext = std::filesystem::path(path).extension().string();
	if (ext.empty()) return "";

	ext = ext.substr(1); // Remove the dot

	// Force the extension to lowercase so "OBJ" matches "obj"
	std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);

	return ext;
}