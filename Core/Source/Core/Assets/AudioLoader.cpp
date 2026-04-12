#include "AudioLoader.h"
#include "SoundAsset.h"

#include "../Engine/Logger.h"

#include <filesystem>

std::shared_ptr<Asset> AudioLoader::load(const std::string& path) {
    if (!std::filesystem::exists(path)) {
        MANGO_CORE_ERROR << "AudioLoader ERROR: File not found: " << path;
        return nullptr;
    }

    auto soundAsset = std::make_shared<SoundAsset>();
    soundAsset->path = path;

    MANGO_CORE_INFO << "Successfully verified Audio Asset: " << path;
    return soundAsset;
}