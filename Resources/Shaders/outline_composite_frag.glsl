#version 330 core
out vec4 FragColor;
in vec2 TexCoords;

uniform sampler2D u_SelectionMask;
uniform vec3 u_OutlineColor;
uniform vec2 u_TexelSize;

void main() {
    // 1. Are we inside the mask? If yes, discard (don't draw over the object)
    float maskCenter = texture(u_SelectionMask, TexCoords).r;
    if (maskCenter > 0.5) discard; 

    // 2. Search neighbors to see if we are next to a white pixel
    float isEdge = 0.0;
    int radius = 2; // Thickness of the outline in pixels
    
    for(int x = -radius; x <= radius; x++) {
        for(int y = -radius; y <= radius; y++) {
            vec2 offset = vec2(x, y) * u_TexelSize;
            isEdge = max(isEdge, texture(u_SelectionMask, TexCoords + offset).r);
        }
    }

    // 3. If we are an edge, color it!
    if (isEdge > 0.0) {
        FragColor = vec4(u_OutlineColor, 1.0);
    } else {
        discard;
    }
}