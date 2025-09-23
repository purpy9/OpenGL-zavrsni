#ifndef SHADER_H
#define SHADER_H

#include <iostream>
#include <string>
#include <fstream>
#include <sstream>

#include <glad/glad.h>
#include <glm.hpp>

class Shader {
public:
	unsigned int ID;

	Shader(const char* vertexPath, const char* fragmentPath);
	~Shader();

	void use() const;

	void setFloat(const std::string& name, float value) const;
	void setInt(const std::string& name, int value) const;
	void setVec3(const std::string& name, const glm::vec3& value) const;
	void setMat4(const std::string& name, const glm::mat4& mat) const;


private:
	std::string loadShaderSource(const std::string& filePath);
	unsigned int compileShader(const char* source, GLenum shaderType) const;
};

#endif