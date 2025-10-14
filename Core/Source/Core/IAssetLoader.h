#ifndef IASSETLOADER_H
#define IASSETLOADER_H

#include <string>
#include <memory>
#include <vector>
#include "Asset.h"

class IAssetLoader {
public:
    virtual ~IAssetLoader() = default;
    virtual std::shared_ptr<Asset> load(const std::string& path) = 0;
    virtual std::vector<const char*> getSupportedExtensions() const = 0;
};

#endif