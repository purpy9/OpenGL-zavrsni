#include "AudioLoader.h"
#include "SoundAsset.h"
#include <filesystem>
#include <iostream>

std::shared_ptr<Asset> AudioLoader::load(const std::string& path) {
	if (!std::filesystem::exists(path)) {
		std::cerr << "AudioLoader ERROR: File not found: " << path << std::endl;
		return nullptr;
	}

	auto soundAsset = std::make_shared<SoundAsset>();
	soundAsset->path = path;

	std::cout << "Successfully verified Audio Asset: " << path << std::endl;
	return soundAsset;
}

