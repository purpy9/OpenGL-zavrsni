#ifndef MESH_H
#define MESH_H

#include <glm.hpp>
#include <vector>
#include <glad/glad.h>
#include "Shader.h"

struct Vertex {
	glm::vec3 Position;
	glm::vec3 Normal;
	glm::vec2 TexCoords;
};

class Mesh {
public:
	std::vector<Vertex> vertices;
	std::vector<GLuint> indices;

	Mesh(std::vector<Vertex>&& verts, std::vector<GLuint>&& inds);
	~Mesh();
	Mesh(const Mesh&) = delete;
	Mesh& operator=(const Mesh&) = delete;
	Mesh(Mesh&& other) noexcept;
	Mesh& operator=(Mesh&& other) noexcept;

	void Draw(const Shader& shader) const;


private:
	GLuint VAO = 0, VBO = 0, EBO = 0;
	void setupMesh();
};

#endif