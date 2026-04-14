#ifndef TEXTURELOADER_H
#define TEXTURELOADER_H

#include "IAssetLoader.h"
#include <vector>
#include <mutex>

class ImageLoader : public IAssetLoader {
public:
	~ImageLoader();
	std::shared_ptr<Asset> load(const std::string& path) override;
	std::vector<const char*> getSupportedExtensions() const override { return { "png", "jpg", "jpeg", "bmp", "tga" }; }

private:
	std::vector<unsigned char*> mLoadedImageData;
	std::mutex m_DataMutex;
};

#endif