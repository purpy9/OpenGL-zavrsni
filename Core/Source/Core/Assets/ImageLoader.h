#ifndef IMAGELOADER_H
#define IMAGELOADER_H

#include "IAssetLoader.h"

class ImageLoader : public IAssetLoader {
public:
    ~ImageLoader() = default; // No custom destructor needed!
    std::shared_ptr<Asset> load(const std::string& path) override;
    std::vector<const char*> getSupportedExtensions() const override { return { "png", "jpg", "jpeg", "bmp", "tga" }; }
};

#endif // !IMAGELOADER_H