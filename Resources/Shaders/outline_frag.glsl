#version 330 core
out vec4 FragColor;

// Using the Mango accent color from your theme
uniform vec4 outlineColor = vec4(1.0, 0.6, 0.22, 1.0); 

void main()
{
    FragColor = outlineColor;
}