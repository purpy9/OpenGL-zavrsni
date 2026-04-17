#ifndef TEXTUREASSET_H
#define TEXTUREASSET_H

#include "Asset.h"
#include "stb_image.h"

struct TextureAsset : public Asset {
    unsigned char* data = nullptr;
    int width = 0;
    int height = 0;
    int channels = 0;

    // Free the data when the asset dies!
    ~TextureAsset() {
        if (data) {
            stbi_image_free(data);
            data = nullptr;
        }
    }
};
#endif // !TEXTUREASSET_H