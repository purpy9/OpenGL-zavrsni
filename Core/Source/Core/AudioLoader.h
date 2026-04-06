#ifndef AUDIOLOADER_H
#define AUDIOLOADER_H

#include "IAssetLoader.h"

class AudioLoader : public IAssetLoader {
public:
	std::shared_ptr<Asset> load(const std::string& path) override;

	std::vector<const char*> getSupportedExtensions() const override {
		return { "wav", "mp3", "ogg", "flac" };
	}
};

#endif // !AUDIOLOADER_H