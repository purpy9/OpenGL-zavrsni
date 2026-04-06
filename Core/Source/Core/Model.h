#ifndef MODEL_H
#define MODEL_H

#include <glm.hpp>
#include <vector>
#include <glad/glad.h>
#include <memory>
#include <string>
#include "Shader.h"
#include "Asset.h"
#include "ModelAsset.h"

class Model;

struct Vertex {
	glm::vec3 Position;
	glm::vec3 Normal;
	glm::vec2 TexCoords;
};

class Mesh {
public:
	Mesh(const ModelAsset::Mesh& assetMesh);
	~Mesh();

	Mesh(const Mesh&) = delete;
	Mesh& operator=(const Mesh&) = delete;
	Mesh(Mesh&& other) noexcept;
	Mesh& operator=(Mesh&& other) noexcept;

	void Draw(const Shader& shader) const;

private:
	std::vector<Vertex> vertices;
	std::vector<GLuint> indices;
	GLuint VAO = 0, VBO = 0, EBO = 0;
	void setupMesh();
};

class Model {
public:
	Model(std::shared_ptr<ModelAsset> asset);
	void Draw(const Shader& shader) const;
	const std::string& GetPath() const { return m_path; }

private:
	std::vector<Mesh> meshes;
	std::string m_path;
};

#endif