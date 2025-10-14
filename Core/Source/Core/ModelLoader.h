#ifndef MODELLOADER_H
#define MODELLOADER_H

#include "IAssetLoader.h"

class GltfLoader : public IAssetLoader {
public:
	std::shared_ptr<Asset> load(const std::string& path) override;
	std::vector<const char*> getSupportedExtensions() const override { return { "gltf", "glb" }; }
};

class ObjLoader : public IAssetLoader {
public:
	std::shared_ptr<Asset> load(const std::string& path) override;
	std::vector<const char*> getSupportedExtensions() const override { return { "obj" }; }
};

class FbxLoader : public IAssetLoader {
public:
	std::shared_ptr<Asset> load(const std::string& path) override;
	std::vector<const char*> getSupportedExtensions() const override { return { "fbx" }; }
};

#endif