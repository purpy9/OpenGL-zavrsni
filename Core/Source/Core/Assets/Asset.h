#ifndef ASSET_H
#define ASSET_H

#include <string>

struct Asset {
    virtual ~Asset() = default;
    std::string path;
};

#endif