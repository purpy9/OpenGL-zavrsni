#version 330 core

layout (location = 0) in vec3 aPosition;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in vec2 aTexCoords;

out vec3 FragPos;
out vec3 Normal;
out vec2 TexCoords;
out vec4 FragPosLightSpace[4]; // Array to hold 4 shadow positions

uniform mat4 uMVP;
uniform mat4 uModelMatrix;
uniform mat4 uLightSpaceMatrices[4]; // 4 Light Cameras

void main() {
    FragPos = vec3(uModelMatrix * vec4(aPosition, 1.0));
    Normal = mat3(transpose(inverse(uModelMatrix))) * aNormal;
    TexCoords = aTexCoords;
    
    // Calculate shadow position for all 4 possible lights
    for(int i = 0; i < 4; i++) {
        FragPosLightSpace[i] = uLightSpaceMatrices[i] * vec4(FragPos, 1.0);
    }
    
    gl_Position = uMVP * vec4(aPosition, 1.0);
}