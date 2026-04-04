#version 330 core
in vec4 FragPos;

uniform vec3 lightPos;
uniform float far_plane; // We will pass the light's Radius here!

void main() {
    float lightDistance = length(FragPos.xyz - lightPos);
    
    // Map to [0, 1] range by dividing by the light's radius
    lightDistance = lightDistance / far_plane;
    
    gl_FragDepth = lightDistance;
}