#ifndef SOUNDASSET_H
#define SOUNDASSET_H

#include "Asset.h"
#include <vector>
#include <cstdint>

struct SoundAsset : public Asset {
	uint32_t sampleRate = 0, channels = 0;
	uint64_t frameCount = 0;
	std::vector<float> pcmFrames;
};

#endif // !SOUNDASSET_H