#include <iostream>
#include "TextureLoader.h"

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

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
		mLoadedImageData.push_back(textureAsset->data);
		std::cout << "Successfully loaded texture: " << path << std::endl;
		return textureAsset;
	}
	else {
		std::cerr << "Failed to load texture file: " << path << " (" << stbi_failure_reason() << ")" << std::endl;
		return nullptr;
	}
}