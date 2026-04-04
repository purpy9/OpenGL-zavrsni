#version 330 core
out vec4 FragColor;

in vec3 FragPos;
in vec3 Normal;
in vec2 TexCoords;
in vec4 FragPosLightSpace[4]; 

// [Keep all your material uniform variables here exactly the same] ...
uniform vec4 uAlbedoColor;
uniform sampler2D uAlbedoMap;
uniform int uUseAlbedoTexture;
uniform float uMetallic;
uniform sampler2D uMetallicMap;
uniform int uUseMetallicTexture;
uniform float uRoughness;
uniform sampler2D uRoughnessMap;
uniform int uUseRoughnessTexture;
uniform float uAO;
uniform sampler2D uAOMap;
uniform int uUseAOTexture;
uniform vec3 uEmissiveColor;
uniform float uEmissiveStrength;
uniform sampler2D uEmissiveMap;
uniform int uUseEmissiveTexture;

uniform sampler2DArray uShadowMap;
uniform samplerCube uPointShadowMaps[4]; // Array of 4 Cubemaps!
uniform vec3 viewPos;

struct Light {
    int type;
    vec3 position;
    vec3 direction;
    vec3 color;
    float intensity;
    float constant;
    float linear;
    float quadratic;
    float radius;
    float cutOff;
    float outerCutOff;
    int castShadows;
};

#define MAX_LIGHTS 4
uniform Light uLights[MAX_LIGHTS];
uniform int uLightCount;

// PCF Offsets from LearnOpenGL
vec3 sampleOffsetDirections[20] = vec3[](
   vec3( 1,  1,  1), vec3( 1, -1,  1), vec3(-1, -1,  1), vec3(-1,  1,  1), 
   vec3( 1,  1, -1), vec3( 1, -1, -1), vec3(-1, -1, -1), vec3(-1,  1, -1),
   vec3( 1,  1,  0), vec3( 1, -1,  0), vec3(-1, -1,  0), vec3(-1,  1,  0),
   vec3( 1,  0,  1), vec3(-1,  0,  1), vec3( 1,  0, -1), vec3(-1,  0, -1),
   vec3( 0,  1,  1), vec3( 0, -1,  1), vec3( 0, -1, -1), vec3( 0,  1, -1)
);   

// Workaround for OpenGL 3.3 dynamic array sampling limitation
float SamplePointShadow(int index, vec3 dir) {
    if (index == 0) return texture(uPointShadowMaps[0], dir).r;
    if (index == 1) return texture(uPointShadowMaps[1], dir).r;
    if (index == 2) return texture(uPointShadowMaps[2], dir).r;
    if (index == 3) return texture(uPointShadowMaps[3], dir).r;
    return 1.0;
}

float PointShadowCalculation(vec3 fragPos, vec3 lightPos, int lightIndex, float far_plane) {
    vec3 fragToLight = fragPos - lightPos;
    float currentDepth = length(fragToLight);
    
    float shadow = 0.0;
    float bias = 0.05;
    int samples = 20;
    float viewDistance = length(viewPos - fragPos);
    float diskRadius = (1.0 + (viewDistance / far_plane)) / 25.0;
    
    for(int i = 0; i < samples; ++i) {
        float closestDepth = SamplePointShadow(lightIndex, fragToLight + sampleOffsetDirections[i] * diskRadius);
        closestDepth *= far_plane;   
        if(currentDepth - bias > closestDepth)
            shadow += 1.0;
    }
    shadow /= float(samples);
    return shadow;
}

float ShadowCalculation(vec4 fragPosLightSpace, vec3 normal, vec3 lightDir, int lightIndex) {
    // [Keep your existing 2D Array Shadow Calculation exactly the same here]
    vec3 projCoords = fragPosLightSpace.xyz / fragPosLightSpace.w;
    projCoords = projCoords * 0.5 + 0.5;
    if(projCoords.z > 1.0) return 0.0;
    float currentDepth = projCoords.z;
    float bias = max(0.005 * (1.0 - dot(normal, lightDir)), 0.0005);
    float shadow = 0.0;
    vec2 texelSize = 1.0 / textureSize(uShadowMap, 0).xy; 
    for(int x = -1; x <= 1; ++x) {
        for(int y = -1; y <= 1; ++y) {
            float pcfDepth = texture(uShadowMap, vec3(projCoords.xy + vec2(x, y) * texelSize, float(lightIndex))).r; 
            shadow += currentDepth - bias > pcfDepth ? 1.0 : 0.0;        
        }    
    }
    shadow /= 9.0;
    return shadow;
}

void main() {
    // ... [Material fetch code remains exactly the same] ...
    vec4 albedoTex = uUseAlbedoTexture == 1 ? texture(uAlbedoMap, TexCoords) : vec4(1.0);
    vec3 albedo = albedoTex.rgb * uAlbedoColor.rgb;
    albedo = pow(albedo, vec3(2.2));

    float metallic = uUseMetallicTexture == 1 ? texture(uMetallicMap, TexCoords).r : uMetallic;
    float roughness = uUseRoughnessTexture == 1 ? texture(uRoughnessMap, TexCoords).r : uRoughness;
    float ao = uUseAOTexture == 1 ? texture(uAOMap, TexCoords).r : uAO;

    vec3 emissiveTex = uUseEmissiveTexture == 1 ? texture(uEmissiveMap, TexCoords).rgb : vec3(1.0);
    vec3 emissive = emissiveTex * uEmissiveColor * uEmissiveStrength;

    vec3 norm = normalize(Normal);
    vec3 viewDir = normalize(viewPos - FragPos);

    vec3 ambient = vec3(0.03) * albedo * ao;
    vec3 result = vec3(0.0);

    for(int i = 0; i < uLightCount; ++i) {
        vec3 lightDir;
        float attenuation = 1.0;
        float spotIntensity = 1.0;

        if (uLights[i].type == 0) { 
            lightDir = normalize(-uLights[i].direction);
        } else { 
            lightDir = normalize(uLights[i].position - FragPos);
            float distance = length(uLights[i].position - FragPos);
            
            // The Radius Cutoff! Objects outside this are completely unlit by this light
            if (distance > uLights[i].radius) continue;

            attenuation = 1.0 / (uLights[i].constant + uLights[i].linear * distance + uLights[i].quadratic * (distance * distance));
            
            if (uLights[i].type == 2) { 
                float theta = dot(lightDir, normalize(-uLights[i].direction)); 
                float epsilon = uLights[i].cutOff - uLights[i].outerCutOff;
                spotIntensity = clamp((theta - uLights[i].outerCutOff) / epsilon, 0.0, 1.0);
            }
        }

        float diff = max(dot(norm, lightDir), 0.0);
        vec3 diffuse = diff * uLights[i].color * uLights[i].intensity * albedo;

        vec3 halfwayDir = normalize(lightDir + viewDir);  
        float specPower = pow(2.0, (1.0 - roughness) * 10.0 + 1.0); 
        float spec = pow(max(dot(norm, halfwayDir), 0.0), specPower);
        vec3 specularColor = mix(vec3(0.04), albedo, metallic);
        vec3 specular = spec * specularColor * uLights[i].intensity * uLights[i].color;

        float shadow = 0.0;
        if (uLights[i].castShadows == 1) {
            if (uLights[i].type == 1) {
                // Route to Cubemap calculation
                shadow = PointShadowCalculation(FragPos, uLights[i].position, i, uLights[i].radius);
            } else {
                // Route to 2D Array calculation
                shadow = ShadowCalculation(FragPosLightSpace[i], norm, lightDir, i);
            }
        }

        result += ((1.0 - shadow) * (diffuse + specular)) * attenuation * spotIntensity;
    }

    result += ambient + emissive;
    result = result / (result + vec3(1.0));
    result = pow(result, vec3(1.0/2.2));

    FragColor = vec4(result, uAlbedoColor.a * albedoTex.a);
}