#version 330 core
layout (location = 0) in vec3 aPos;

uniform mat4 uVP;
uniform mat4 uModel;

out vec3 vWorldPos;

void main()
{
	vWorldPos = vec3(uModel * vec4(aPos, 1.0));

	gl_Position = uVP * vec4(vWorldPos, 1.0);
}