#include "ImageLoader.h"
#include "TextureAsset.h"
#include "stb_image.h"

#include "../Engine/Logger.h"

ImageLoader::~ImageLoader() {
    for (auto data : mLoadedImageData) {
        stbi_image_free(data);
    }
}

std::shared_ptr<Asset> ImageLoader::load(const std::string& path) {
    auto textureAsset = std::make_shared<TextureAsset>();
    textureAsset->path = path;

    stbi_set_flip_vertically_on_load(true);
    textureAsset->data = stbi_load(path.c_str(), &textureAsset->width, &textureAsset->height, &textureAsset->channels, 0);

    if (textureAsset->data) {
        {
            std::lock_guard<std::mutex> lock(m_DataMutex);
            mLoadedImageData.push_back(textureAsset->data);
        }

        MANGO_CORE_INFO << "Successfully loaded texture: " << path;
        return textureAsset;
    }
    else {
        MANGO_CORE_ERROR << "Failed to load texture file: " << path << " (" << stbi_failure_reason() << ")";
        return nullptr;
    }
}