#version 330 core

out vec4 FragColor;

in vec3 FragPos;
in vec3 Normal;
in vec2 TexCoords;

// Point Light structure
struct PointLight {
    vec3 position;
    vec3 color;
    float intensity;
    float constant;
    float linear;
    float quadratic;
};

// Maximum 8 point lights
#define MAX_POINT_LIGHTS 8
uniform PointLight uPointLights[MAX_POINT_LIGHTS];
uniform int uNumPointLights;
uniform vec3 uViewPos;

// Material properties
uniform vec4 uAlbedoColor;
uniform vec3 uEmissiveColor;
uniform float uMetallic;
uniform float uRoughness;
uniform float uAO;
uniform float uEmissiveStrength;
uniform float uNormalStrength;

// Texture flags
uniform int uUseAlbedoTexture;
uniform int uUseNormalTexture;
uniform int uUseMetallicTexture;
uniform int uUseRoughnessTexture;
uniform int uUseAOTexture;
uniform int uUseEmissiveTexture;

// Textures
uniform sampler2D uAlbedoTexture;
uniform sampler2D uNormalTexture;
uniform sampler2D uMetallicTexture;
uniform sampler2D uRoughnessTexture;
uniform sampler2D uAOTexture;
uniform sampler2D uEmissiveTexture;

// Calculate point light contribution
vec3 CalcPointLight(PointLight light, vec3 normal, vec3 fragPos, vec3 viewDir, vec3 albedo, float roughness, float metallic) {
    vec3 lightDir = normalize(light.position - fragPos);
    
    // Diffuse shading
    float diff = max(dot(normal, lightDir), 0.0);
    
    // Specular shading (Blinn-Phong)
    vec3 halfwayDir = normalize(lightDir + viewDir);
    float spec = pow(max(dot(normal, halfwayDir), 0.0), (1.0 - roughness) * 128.0);
    
    // Attenuation
    float distance = length(light.position - fragPos);
    float attenuation = 1.0 / (light.constant + light.linear * distance + light.quadratic * (distance * distance));
    
    // Combine results
    vec3 ambient = 0.1 * albedo;
    vec3 diffuse = diff * albedo * light.color;
    vec3 specular = spec * mix(vec3(0.04), albedo, metallic) * light.color;
    
    return (ambient + diffuse + specular) * attenuation * light.intensity;
}

void main() {
    // Sample textures or use uniform values
    vec3 albedo = uUseAlbedoTexture == 1 ? 
        texture(uAlbedoTexture, TexCoords).rgb * uAlbedoColor.rgb : 
        uAlbedoColor.rgb;
    
    float metallic = uUseMetallicTexture == 1 ? 
        texture(uMetallicTexture, TexCoords).r : 
        uMetallic;
    
    float roughness = uUseRoughnessTexture == 1 ? 
        texture(uRoughnessTexture, TexCoords).r : 
        uRoughness;
    
    float ao = uUseAOTexture == 1 ? 
        texture(uAOTexture, TexCoords).r : 
        uAO;
    
    vec3 emissive = uUseEmissiveTexture == 1 ? 
        texture(uEmissiveTexture, TexCoords).rgb * uEmissiveColor : 
        uEmissiveColor;
    
    // Normal mapping (simplified - would need tangent space in production)
    vec3 normal = normalize(Normal);
    if (uUseNormalTexture == 1) {
        // This is a simplified normal mapping without tangent space
        // For proper normal mapping, you'd need tangent and bitangent vectors
        vec3 normalMap = texture(uNormalTexture, TexCoords).rgb;
        normalMap = normalize(normalMap * 2.0 - 1.0);
        normal = normalize(normal + normalMap * uNormalStrength);
    }
    
    vec3 viewDir = normalize(uViewPos - FragPos);
    
    // Calculate lighting from all point lights
    vec3 lighting = vec3(0.0);
    for (int i = 0; i < uNumPointLights && i < MAX_POINT_LIGHTS; ++i) {
        lighting += CalcPointLight(uPointLights[i], normal, FragPos, viewDir, albedo, roughness, metallic);
    }
    
    // Apply ambient occlusion
    lighting *= ao;
    
    // Add emissive
    lighting += emissive * uEmissiveStrength;
    
    // Output final color
    FragColor = vec4(lighting, uAlbedoColor.a);
}
