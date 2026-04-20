#ifndef MODEL_H
#define MODEL_H

#include "Shader.h"
#include "../Assets/Asset.h"
#include "../Assets/ModelAsset.h"

#include <glad/glad.h>
#include <glm.hpp>
#include <vector>
#include <memory>
#include <string>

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

	const std::vector<Vertex>& GetVertices() const { return vertices; }
	const std::vector<GLuint>& GetIndices() const { return indices; }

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

	const std::vector<Mesh>& GetMeshes() const { return meshes; }

private:
	std::vector<Mesh> meshes;
	std::string m_path;
};

#endif