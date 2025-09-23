#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in vec2 aTexCoords;

out vec3 vNormal;
out vec3 vFragPos;

uniform mat4 uMVP;
uniform mat4 uModelMatrix;

void main()
{
    gl_Position = uMVP * vec4(aPos, 1.0);
    // Transform vertex position and normal to world space for lighting
    vFragPos = vec3(uModelMatrix * vec4(aPos, 1.0));
    // Use transpose(inverse(model)) for normals to handle non-uniform scaling
    vNormal = mat3(transpose(inverse(uModelMatrix))) * aNormal;
}
