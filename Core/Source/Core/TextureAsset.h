#ifndef TEXTUREASSET_H
#define TEXTUREASSET_H

#include "Asset.h"

struct TextureAsset : public Asset {
	int width = 0, height = 0, channels = 0;
	unsigned char* data = nullptr;
};

#endif // !TEXTUREASSET_H