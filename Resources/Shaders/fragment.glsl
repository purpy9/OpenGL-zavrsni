#version 330 core
out vec4 FragColor;

in vec3 vNormal;
in vec3 vFragPos;

uniform float uTime;
uniform vec4 uColor;   // ✅ Now includes alpha

void main()
{
    // Simple directional light
    vec3 lightDir = normalize(vec3(0.5, 1.0, 0.75));
    vec3 norm = normalize(vNormal);
    float diff = max(dot(norm, lightDir), 0.0);
    vec3 diffuse = diff * vec3(1.0); // white light
    
    vec3 ambient = 0.2 * vec3(1.0, 0.8, 0.9);

    vec3 litColor = (ambient + diffuse) * uColor.rgb;

    FragColor = vec4(litColor, uColor.a); // ✅ preserve alpha
}