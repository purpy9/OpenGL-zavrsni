#ifndef RENDERPROCESS_H
#define RENDERPROCESS_H

#include "../ECS/LightModule.h"
#include "../Engine/ProjectSettings.h"
#include "../Graphics/DebugRenderer.h"

#include <glm.hpp>
#include <vector>
#include <memory>

class Stage;
class Shader;

struct LightData {
    int type;
    glm::vec3 position;
    glm::vec3 direction;
    glm::vec3 color;
    float intensity;
    float constant;
    float linear;
    float quadratic;
    float radius;
    float cutOff;
    float outerCutOff;
    int castShadows;
};

class RenderProcess {
public:
    RenderProcess();
    ~RenderProcess();

    // Change this line in RenderProcess.h:
    void Draw(Stage& stage, const glm::mat4& viewMatrix, const glm::mat4& projectionMatrix,
        const glm::vec3& cameraPos, const GraphicsSettings& settings);
    void DrawDebugGraphics(const glm::mat4& viewMatrix, const glm::mat4& projectionMatrix, Mango::DebugRenderer* debugRenderer);

private:
    void InitShadowMap();
    void InitDebug();
    void GetLights(Stage& stage, std::vector<LightData>& outLights);

    glm::mat4 mViewMatrix = glm::mat4(1.0f);
    glm::mat4 mProjectionMatrix = glm::mat4(1.0f);

    // Directional & Spot Shadows
    unsigned int m_depthMapFBO = 0;
    unsigned int m_depthMapArray = 0;
    const unsigned int SHADOW_WIDTH = 2048;
    const unsigned int SHADOW_HEIGHT = 2048;

    // Point Light Shadows
    unsigned int m_pointDepthMapFBO = 0;
    unsigned int m_pointDepthMaps[4] = { 0 }; // Array of 4 Cubemaps
    const unsigned int POINT_SHADOW_RES = 1024; // 1024 is plenty for point lights

    std::shared_ptr<Shader> m_shadowShader;
    std::shared_ptr<Shader> m_pointShadowShader;

    unsigned int m_DebugVAO = 0;
    unsigned int m_DebugVBO = 0;
    std::shared_ptr<Shader> m_DebugLineShader;

    // --- SKYBOX ---
    unsigned int m_SkyboxVAO = 0;
    unsigned int m_SkyboxVBO = 0;
    unsigned int m_SkyboxTexture = 0;
    std::shared_ptr<Shader> m_SkyboxShader;

    void InitSkybox();
    unsigned int LoadCubemap(const std::vector<std::string>& faces);
};

#endif