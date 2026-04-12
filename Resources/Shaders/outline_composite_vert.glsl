#version 330 core
out vec2 TexCoords;

void main() {
    // Magic Fullscreen Quad without needing a VBO!
    vec2 vertices[6] = vec2[](
        vec2(-1.0,  1.0), vec2(-1.0, -1.0), vec2( 1.0, -1.0),
        vec2(-1.0,  1.0), vec2( 1.0, -1.0), vec2( 1.0,  1.0)
    );
    vec2 texCoords[6] = vec2[](
        vec2(0.0, 1.0), vec2(0.0, 0.0), vec2(1.0, 0.0),
        vec2(0.0, 1.0), vec2(1.0, 0.0), vec2(1.0, 1.0)
    );

    TexCoords = texCoords[gl_VertexID];
    gl_Position = vec4(vertices[gl_VertexID], 0.0, 1.0);
}