#version 330 core
layout (location = 0) in vec3 aPos;

out vec3 TexCoords; // For Cubemap
out vec3 WorldPos;  // For Procedural Math

uniform mat4 uProjection;
uniform mat4 uView;

void main() {
    WorldPos = aPos; // Raw Z-Up position
    
    // Z-UP TO Y-UP SWIZZLE for Cubemap sampling
    TexCoords = vec3(aPos.x, aPos.z, -aPos.y); 
    
    vec4 pos = uProjection * uView * vec4(aPos, 1.0);
    gl_Position = pos.xyww; // Force depth to 1.0
}