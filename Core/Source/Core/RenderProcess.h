#ifndef RENDERPROCESS_H
#define RENDERPROCESS_H

#include <glm.hpp>

class Stage;

class RenderProcess {
public:
	void Draw(Stage& stage, const glm::mat4& viewMatrix, const glm::mat4& projectionMatrix);


private:
	glm::mat4 mViewMatrix = glm::mat4(1.0f);
	glm::mat4 mProjectionMatrix = glm::mat4(1.0f);
};

#endif