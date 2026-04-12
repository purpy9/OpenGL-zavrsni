#ifndef ASSETEVENTS_H
#define ASSETEVENTS_H

#include <memory>

template<typename T>
struct AssetLoadedEvent {
	std::shared_ptr<T> asset;
};

#endif // !ASSETEVENTS_H