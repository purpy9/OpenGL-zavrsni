#version 330 core
out vec4 FragColor;

in vec3 TexCoords;
in vec3 WorldPos;

uniform int uSkyboxType;      // 0 = Procedural, 1 = Cubemap
uniform samplerCube uSkybox;
uniform vec3 uSunDirection;   // Sent from your Directional Light

void main() {
    vec3 envColor;

    if (uSkyboxType == 0) {
        // --- PROCEDURAL SKYBOX ---
        vec3 viewDir = normalize(WorldPos); // Z is Up!
        
        // 1. Sky Gradient Colors
        vec3 zenithColor = vec3(0.15, 0.40, 0.80);  // Deep Blue
        vec3 horizonColor = vec3(0.70, 0.85, 0.95); // Hazy Light Blue
        vec3 groundColor = vec3(0.10, 0.10, 0.12);  // Dark Ground
        
        // 2. Blend based on Z height
        float skyBlend = clamp(viewDir.z, 0.0, 1.0);
        vec3 skyColor = mix(horizonColor, zenithColor, skyBlend);
        
        // Darken below the horizon
        if (viewDir.z < 0.0) {
            skyColor = mix(horizonColor, groundColor, clamp(-viewDir.z * 5.0, 0.0, 1.0));
        }

        // 3. Draw the Sun Disc
        // Compare view direction to where the sun is coming from
        float sunDot = dot(viewDir, normalize(-uSunDirection));
        
        float sunIntensity = smoothstep(0.998, 0.999, sunDot); // Hard inner sun
        float sunGlow = smoothstep(0.950, 0.999, sunDot) * 0.5; // Soft outer glow
        
        vec3 sunColor = vec3(1.0, 0.95, 0.8);
        
        envColor = skyColor + (sunColor * sunIntensity) + (sunColor * sunGlow);
        
    } else {
        // --- CUBEMAP SKYBOX ---
        envColor = texture(uSkybox, TexCoords).rgb;
    }
    
    // HDR Tonemapping & Gamma Correction
    envColor = envColor / (envColor + vec3(1.0));
    envColor = pow(envColor, vec3(1.0/2.2)); 
    
    FragColor = vec4(envColor, 1.0);
}