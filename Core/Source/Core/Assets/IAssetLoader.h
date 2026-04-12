#ifndef IASSETLOADER_H
#define IASSETLOADER_H

#include <string>
#include <vector>
#include <memory>
#include "Asset.h"

class IAssetLoader {
public:
    virtual ~IAssetLoader() = default;

    virtual std::shared_ptr<Asset> load(const std::string& path) = 0;

    virtual bool finalize(std::shared_ptr<Asset> asset) { return true; }

    virtual std::vector<const char*> getSupportedExtensions() const = 0;
};

#endif