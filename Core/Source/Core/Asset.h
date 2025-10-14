#ifndef ASSET_H
#define ASSET_H

#include <string>
#include <vector>
#include <memory>
#include <tuple> 
#include <glm.hpp>

struct Asset {
	virtual ~Asset() = default;
	std::string path;
};

struct ModelAsset : public Asset {
	struct Vertex {
		glm::vec3 Position;
		glm::vec3 Normal;
		glm::vec2 TexCoords;

		bool operator<(const Vertex& other) const {
			// This correctly compares each member in a defined order, ignoring padding.
			return std::tie(Position.x, Position.y, Position.z,
				Normal.x, Normal.y, Normal.z,
				TexCoords.x, TexCoords.y) <
				std::tie(other.Position.x, other.Position.y, other.Position.z,
					other.Normal.x, other.Normal.y, other.Normal.z,
					other.TexCoords.x, other.TexCoords.y);
		}
	};

	struct Mesh {
		std::string name;
		std::vector<Vertex> vertices;
		std::vector<uint32_t> indices;
	};

	std::vector<Mesh> meshes;
};

struct TextureAsset : public Asset {
	int width = 0;
	int height = 0;
	int channels = 0;
	unsigned char* data = nullptr;
};

struct SoundAsset : public Asset {
	uint32_t sampleRate = 0;
	uint32_t channels = 0;
	uint64_t frameCount = 0;
	std::vector<float> pcmFrames;
};

template<typename T>
struct AssetLoadedEvent {
	std::shared_ptr<T> asset;
};

#endif