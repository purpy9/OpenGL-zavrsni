#ifndef LIGHTMODULE_H
#define LIGHTMODULE_H

#include <glm.hpp>
#include "Module.h" // Added the include

enum class LightType {
    Directional = 0,
    Point = 1,
    Spot = 2
};

// Added : public Module
struct LightModule : public Module {
    LightType type = LightType::Point;
    glm::vec3 color = glm::vec3(1.0f, 1.0f, 1.0f);
    float intensity = 1.0f;
    bool enabled = true;
    bool castShadows = true;

    // Point & Spot Light Attenuation
    float constant = 1.0f;
    float linear = 0.09f;
    float quadratic = 0.032f;
    float radius = 10.0f;

    // Spot Light specific (stored as angles in degrees for UI, converted to cos() in shader)
    float cutOff = 12.5f;
    float outerCutOff = 15.0f;
};

#endif // !LIGHTMODULE_H