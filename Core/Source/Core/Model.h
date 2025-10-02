#ifndef MODEL_H
#define MODEL_H

#include <vector>
#include <string>
#include "Mesh.h"

#include "cgltf.h"

class Model {
public:
	std::vector<Mesh> meshes;

	bool loadFromFile(const std::string& path);
	void Draw(const Shader& shader) const;
	void Cleanup();
};

#endif