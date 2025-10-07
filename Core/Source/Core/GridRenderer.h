#ifndef GRIDRENDERER_H
#define GRIDRENDERER_H

#include <glm.hpp>
#include <vector>
#include "Shader.h"

class GridRenderer
{
public:
	GridRenderer(int size = 100, int divisions = 100);
	~GridRenderer();

	GridRenderer(const GridRenderer&) = delete;
	GridRenderer& operator=(const GridRenderer&) = delete;

	void draw(const glm::mat4& viewPM, const glm::vec3& cameraPos);


private:
	Shader mShader;
	GLuint mVAO, mVBO;
	int mVertexCount;
	glm::vec4 mColor;

	int mSize, mDivisions;
};

#endif