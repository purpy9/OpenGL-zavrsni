#version 330 core
out vec4 FragColor;

in vec3 FragPos;
in vec3 Normal;
in vec2 TexCoords;
in vec4 FragPosLightSpace[4]; 

// --- Material Uniforms ---
uniform vec4 uAlbedoColor;
uniform sampler2D uAlbedoTexture;
uniform int uUseAlbedoTexture;

uniform sampler2D uNormalTexture;
uniform int uUseNormalTexture;
uniform float uNormalStrength;

uniform float uMetallic;
uniform sampler2D uMetallicTexture;
uniform int uUseMetallicTexture;

uniform float uRoughness;
uniform sampler2D uRoughnessTexture;
uniform int uUseRoughnessTexture;

uniform float uAO;
uniform sampler2D uAOTexture;
uniform int uUseAOTexture;

uniform vec3 uEmissiveColor;
uniform float uEmissiveStrength;
uniform sampler2D uEmissiveTexture;
uniform int uUseEmissiveTexture;

uniform vec2 uUVTiling;
uniform int uUseAlphaCutoff;
uniform float uAlphaCutoff;

// --- Shadow Mapping Uniforms ---
uniform sampler2DArray uShadowMap;
uniform samplerCube uPointShadowMaps[4];

// --- Global Uniforms ---
uniform vec3 viewPos;
uniform vec3 ambientLight; 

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

const float PI = 3.14159265359;

// ==========================================
// ROBUST TANGENT GENERATION (NaN Safety Net)
// ==========================================
vec3 getNormalFromMap(vec2 tiledCoords) {
    if (uUseNormalTexture == 0) return normalize(Normal);

    vec3 tangentNormal = texture(uNormalTexture, tiledCoords).xyz * 2.0 - 1.0;
    tangentNormal.xy *= uNormalStrength; 
	tangentNormal = normalize(tangentNormal);

    vec3 Q1  = dFdx(FragPos);
    vec3 Q2  = dFdy(FragPos);
    vec2 st1 = dFdx(tiledCoords);
    vec2 st2 = dFdy(tiledCoords);

    vec3 N = normalize(Normal);
    float det = st1.s * st2.t - st2.s * st1.t;
    
    // THE FIX: If the 3D model has broken/stretched UVs, the determinant is 0.
    // Dividing by 0 causes NaN black holes. We catch it here and fall back to the base normal!
	if (abs(det) < 0.000000001) { // Added more zeros!
		return N;
	}

    float invDet = 1.0 / det;
    vec3 T = normalize((Q1 * st2.t - Q2 * st1.t) * invDet);
    vec3 B = normalize((Q2 * st1.s - Q1 * st2.s) * invDet);

    // Gram-Schmidt orthogonalize
    T = normalize(T - N * dot(N, T));
    B = normalize(B - N * dot(N, B) - T * dot(T, B)); 

    mat3 TBN = mat3(T, B, N);
    return normalize(TBN * tangentNormal);
}

// ==========================================
// LEARN OPENGL: COOK-TORRANCE BRDF
// ==========================================
float DistributionGGX(vec3 N, vec3 H, float roughness) {
    float a = roughness*roughness;
    float a2 = a*a;
    float NdotH = max(dot(N, H), 0.0);
    float NdotH2 = NdotH*NdotH;

    float nom   = a2;
    float denom = (NdotH2 * (a2 - 1.0) + 1.0);
    denom = PI * denom * denom;

    return nom / max(denom, 0.0000001);
}

float GeometrySchlickGGX(float NdotV, float roughness) {
    float r = (roughness + 1.0);
    float k = (r*r) / 8.0;

    float nom   = NdotV;
    float denom = NdotV * (1.0 - k) + k;

    return nom / max(denom, 0.0000001);
}

float GeometrySmith(vec3 N, vec3 V, vec3 L, float roughness) {
    float NdotV = max(dot(N, V), 0.0);
    float NdotL = max(dot(N, L), 0.0);
    float ggx2 = GeometrySchlickGGX(NdotV, roughness);
    float ggx1 = GeometrySchlickGGX(NdotL, roughness);

    return ggx1 * ggx2;
}

vec3 fresnelSchlick(float cosTheta, vec3 F0) {
    return F0 + (1.0 - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}

// ==========================================
// SHADOW MATH
// ==========================================
vec3 sampleOffsetDirections[20] = vec3[](
   vec3( 1,  1,  1), vec3( 1, -1,  1), vec3(-1, -1,  1), vec3(-1,  1,  1), 
   vec3( 1,  1, -1), vec3( 1, -1, -1), vec3(-1, -1, -1), vec3(-1,  1, -1),
   vec3( 1,  1,  0), vec3( 1, -1,  0), vec3(-1, -1,  0), vec3(-1,  1,  0),
   vec3( 1,  0,  1), vec3(-1,  0,  1), vec3( 1,  0, -1), vec3(-1,  0, -1),
   vec3( 0,  1,  1), vec3( 0, -1,  1), vec3( 0, -1, -1), vec3( 0,  1, -1)
);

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
        if(currentDepth - bias > closestDepth) shadow += 1.0;
    }
    return shadow / float(samples);
}

float ShadowCalculation(vec4 fragPosLS, vec3 normal, vec3 lightDir, int lightIndex) {
    vec3 projCoords = fragPosLS.xyz / fragPosLS.w;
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
    return shadow / 9.0;
}

// ==========================================
// MAIN PBR LOOP
// ==========================================
void main() {
    vec2 tiledTexCoords = TexCoords * uUVTiling;

    vec4 albedoTex = uUseAlbedoTexture == 1 ? texture(uAlbedoTexture, tiledTexCoords) : vec4(1.0);
    
    // SAFE ALPHA CUTOFF
    float finalAlpha = uAlbedoColor.a * albedoTex.a;
    if (uUseAlphaCutoff == 1 && finalAlpha < uAlphaCutoff) {
        discard;
    }

    // Gamma correct Albedo into Linear Space
    vec3 albedo = pow(albedoTex.rgb * uAlbedoColor.rgb, vec3(2.2));
    
    // Physical Maps (already in Linear Space)
    float metallic = uUseMetallicTexture == 1 ? texture(uMetallicTexture, tiledTexCoords).r : uMetallic;
    float roughness = uUseRoughnessTexture == 1 ? texture(uRoughnessTexture, tiledTexCoords).r : uRoughness;
    float ao = uUseAOTexture == 1 ? texture(uAOTexture, tiledTexCoords).r : uAO;
    
    vec3 emissiveTex = uUseEmissiveTexture == 1 ? texture(uEmissiveTexture, tiledTexCoords).rgb : vec3(1.0);
    vec3 emissive = emissiveTex * uEmissiveColor * uEmissiveStrength;

    vec3 N = getNormalFromMap(tiledTexCoords);
    vec3 V = normalize(viewPos - FragPos);

    // Reflectance at normal incidence (F0)
    vec3 F0 = vec3(0.04); 
    F0 = mix(F0, albedo, metallic);

    vec3 Lo = vec3(0.0);

    for(int i = 0; i < uLightCount; ++i) {
        vec3 L;
        float attenuation = 1.0;
        float spotIntensity = 1.0;

        if (uLights[i].type == 0) { 
            L = normalize(-uLights[i].direction);
        } else { 
            L = normalize(uLights[i].position - FragPos);
            float distance = length(uLights[i].position - FragPos);
            float safeRadius = max(uLights[i].radius, 0.1); 
            if (distance > safeRadius) continue; 
            
            attenuation = 1.0 / (uLights[i].constant + uLights[i].linear * distance + uLights[i].quadratic * (distance * distance));
            
            if (uLights[i].type == 2) { 
                float theta = dot(L, normalize(-uLights[i].direction));
                float epsilon = max(uLights[i].cutOff - uLights[i].outerCutOff, 0.0001); 
                spotIntensity = clamp((theta - uLights[i].outerCutOff) / epsilon, 0.0, 1.0);
            }
        }

        vec3 H = normalize(V + L);

        // Cook-Torrance BRDF math
        float NDF = DistributionGGX(N, H, roughness);   
        float G   = GeometrySmith(N, V, L, roughness);      
        vec3 F    = fresnelSchlick(max(dot(H, V), 0.0), F0);       
        
        vec3 numerator    = NDF * G * F;
        float denominator = 4.0 * max(dot(N, V), 0.0) * max(dot(N, L), 0.0) + 0.0001;
        vec3 specular     = numerator / denominator;
        
        // Energy conservation
        vec3 kS = F;
        vec3 kD = vec3(1.0) - kS;
        kD *= 1.0 - metallic;	  

        float NdotL = max(dot(N, L), 0.0);        

        float shadow = 0.0;
        if (uLights[i].castShadows == 1) {
            if (uLights[i].type == 1) {
                shadow = PointShadowCalculation(FragPos, uLights[i].position, i, uLights[i].radius);
            } else {
                shadow = ShadowCalculation(FragPosLightSpace[i], N, L, i);
            }
        }

        Lo += ((1.0 - shadow) * (kD * albedo / PI + specular)) * uLights[i].color * uLights[i].intensity * attenuation * spotIntensity * NdotL;
    }

    vec3 ambient = max(ambientLight, vec3(0.03)) * albedo * ao;
    vec3 color = ambient + Lo + emissive;

    // HDR Tonemapping & Gamma Correction
    color = color / (color + vec3(1.0));
    color = pow(color, vec3(1.0/2.2)); 

    FragColor = vec4(color, 1.0);
}