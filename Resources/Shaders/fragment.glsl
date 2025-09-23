#version 330 core
out vec4 FragColor;

in vec3 vNormal;
in vec3 vFragPos;

uniform float uTime;

void main()
{
    // Simple directional lighting
    vec3 lightDir = normalize(vec3(0.5, 1.0, 0.75));
    vec3 norm = normalize(vNormal);
    float diff = max(dot(norm, lightDir), 0.0);
    vec3 diffuse = diff * vec3(1.0, 1.0, 1.0); // White light
    
    vec3 ambient = 0.2 * vec3(1.0, 0.8, 0.9); // A slight purple ambient light

    // A base color for the object
    vec3 objectColor = vec3(0.6, 0.2, 0.8);

    vec3 result = (ambient + diffuse) * objectColor;
    FragColor = vec4(result, 1.0);
}
