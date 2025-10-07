#define GLM_ENABLE_EXPERIMENTAL
#include "GridRenderer.h"
#include <glad/glad.h>
#include <gtc/matrix_transform.hpp>
#include <cmath>

GridRenderer::GridRenderer(int size, int divisions)
	: mShader("resources/shaders/grid_vertex.glsl", "resources/shaders/grid_fragment.glsl"),
	mVAO(0), mVBO(0), mVertexCount(0), mColor(0.3f, 0.3f, 0.3f, 1.0f),
	mSize(size), mDivisions(divisions) {

	std::vector<glm::vec3> vertices;
	float halfSize = static_cast<float>(size);
	float step = halfSize / divisions;

	for (int i = -divisions; i <= divisions; i++) {
		vertices.push_back(glm::vec3(i * step, -halfSize, 0.0f));
		vertices.push_back(glm::vec3(i * step, halfSize, 0.0f));

		vertices.push_back(glm::vec3(-halfSize, i * step, 0.0f));
		vertices.push_back(glm::vec3(halfSize, i * step, 0.0f));
	}

	mVertexCount = static_cast<int>(vertices.size());

	glGenVertexArrays(1, &mVAO);
	glGenBuffers(1, &mVBO);

	glBindVertexArray(mVAO);

	glBindBuffer(GL_ARRAY_BUFFER, mVBO);
	glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(glm::vec3), vertices.data(), GL_STATIC_DRAW);

	glEnableVertexAttribArray(0);
	glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(glm::vec3), (void*)0);

	glBindBuffer(GL_ARRAY_BUFFER, 0);
	glBindVertexArray(0);
}

GridRenderer::~GridRenderer() {
	glDeleteVertexArrays(1, &mVAO);
	glDeleteBuffers(1, &mVBO);
}

void GridRenderer::draw(const glm::mat4& viewPM, const glm::vec3& cameraPos) {
	mShader.Use();

	float step = static_cast<float>(mSize) / mDivisions;
	float snappedX = round(cameraPos.x / step) * step;
	float snappedY = round(cameraPos.y / step) * step;
	glm::vec3 gridCenter = glm::vec3(snappedX, snappedY, 0.0f);

	glm::mat4 model = glm::translate(glm::mat4(1.0f), gridCenter);

	mShader.SetMat4("uVP", viewPM);
	mShader.SetMat4("uModel", model);
	mShader.SetVec3("uCameraPos", cameraPos);
	mShader.SetVec4("uColor", mColor);
	mShader.SetFloat("uFadeRadius", static_cast<float>(mSize));

	glBindVertexArray(mVAO);
	glDrawArrays(GL_LINES, 0, mVertexCount);
	glBindVertexArray(0);
}