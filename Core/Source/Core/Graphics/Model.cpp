#include "Model.h"
#include "../Assets/ModelAsset.h"

#include <utility>
#include <cstring>
#include <type_traits>

Mesh::Mesh(const ModelAsset::Mesh& assetMesh) {
	static_assert(sizeof(Vertex) == sizeof(ModelAsset::Vertex), "Vertex structs in Model.h and Asset.h must match in size");
	static_assert(std::is_same<decltype(Vertex::Position), decltype(ModelAsset::Vertex::Position)>::value, "Vertex Position types must match");
	static_assert(std::is_same<decltype(Vertex::Normal), decltype(ModelAsset::Vertex::Normal)>::value, "Vertex Normal types must match");
	static_assert(std::is_same<decltype(Vertex::TexCoords), decltype(ModelAsset::Vertex::TexCoords)>::value, "Vertex TexCoords types must match");


	this->vertices.resize(assetMesh.vertices.size());
	memcpy(this->vertices.data(), assetMesh.vertices.data(), assetMesh.vertices.size() * sizeof(Vertex));

	this->indices.assign(assetMesh.indices.begin(), assetMesh.indices.end());

	setupMesh();
}

Mesh::~Mesh() {
	glDeleteVertexArrays(1, &VAO);
	glDeleteBuffers(1, &VBO);
	glDeleteBuffers(1, &EBO);
}

Mesh::Mesh(Mesh&& other) noexcept
	: vertices(std::move(other.vertices)), indices(std::move(other.indices)),
	VAO(other.VAO), VBO(other.VBO), EBO(other.EBO) {
	other.VAO = 0; other.VBO = 0; other.EBO = 0;
}

Mesh& Mesh::operator=(Mesh&& other) noexcept {
	if (this != &other) {
		glDeleteVertexArrays(1, &VAO);
		glDeleteBuffers(1, &VBO);
		glDeleteBuffers(1, &EBO);
		vertices = std::move(other.vertices);
		indices = std::move(other.indices);
		VAO = other.VAO; VBO = other.VBO; EBO = other.EBO;
		other.VAO = 0; other.VBO = 0; other.EBO = 0;
	}
	return *this;
}

void Mesh::setupMesh() {
	glGenVertexArrays(1, &VAO);
	glGenBuffers(1, &VBO);
	glGenBuffers(1, &EBO);
	glBindVertexArray(VAO);
	glBindBuffer(GL_ARRAY_BUFFER, VBO);
	glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(Vertex), vertices.data(), GL_STATIC_DRAW);
	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
	glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);

	// Vertex Attributes
	glEnableVertexAttribArray(0);
	glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, Position));
	glEnableVertexAttribArray(1);
	glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, Normal));
	glEnableVertexAttribArray(2);
	glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, TexCoords));

	glBindVertexArray(0);
}

void Mesh::Draw(const Shader& shader) const {
	glBindVertexArray(VAO);
	glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(indices.size()), GL_UNSIGNED_INT, 0);
	glBindVertexArray(0);
}

Model::Model(std::shared_ptr<ModelAsset> asset) : m_path(asset->path) {
	for (const auto& assetMesh : asset->meshes) {
		meshes.emplace_back(assetMesh);
	}
}

void Model::Draw(const Shader& shader) const {
	for (const auto& m : meshes) {
		m.Draw(shader);
	}
}