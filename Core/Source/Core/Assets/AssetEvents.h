#ifndef ASSETEVENTS_H
#define ASSETEVENTS_H

#include <memory>
#include <string>

template<typename T>
struct AssetLoadedEvent {
    std::shared_ptr<T> asset;
};

struct SceneLoadEvent {
    std::string filepath;
};

struct PrefabEditEvent {
    std::string filepath;
};

struct AssetSelectedEvent {
    std::string filepath;
};

#endif // !ASSETEVENTS_H