#include "RenderProcess.h"
#include "Stage.h"
#include "Entity.h"
#include "TransformModule.h"
#include "RenderModule.h"
#include "LightModule.h"
#include "Material.h"
#include "Shader.h"
#include "Model.h"
#include <glad/glad.h>
#include <gtc/matrix_transform.hpp>
#include <string>
#include <cstddef>

RenderProcess::RenderProcess() {
    InitShadowMap();

    m_shadowShader = std::make_shared<Shader>("resources/shaders/shadow_vert.glsl", "resources/shaders/shadow_frag.glsl");
    m_pointShadowShader = std::make_shared<Shader>("resources/shaders/shadow_point_vert.glsl", "resources/shaders/shadow_point_frag.glsl", "resources/shaders/shadow_point_geom.glsl");
    m_DebugLineShader = std::make_shared<Shader>("resources/shaders/debug_line_vert.glsl", "resources/shaders/debug_line_frag.glsl");

    InitDebug();
}

RenderProcess::~RenderProcess() {
    glDeleteFramebuffers(1, &m_depthMapFBO);
    glDeleteTextures(1, &m_depthMapArray);
    glDeleteFramebuffers(1, &m_pointDepthMapFBO);
    glDeleteTextures(4, m_pointDepthMaps);

    // --- DEBUG CLEANUP ---
    glDeleteVertexArrays(1, &m_DebugVAO);
    glDeleteBuffers(1, &m_DebugVBO);
}

void RenderProcess::InitShadowMap() {
    // 1. Dir/Spot 2D Texture Array
    glGenFramebuffers(1, &m_depthMapFBO);
    glGenTextures(1, &m_depthMapArray);
    glBindTexture(GL_TEXTURE_2D_ARRAY, m_depthMapArray);
    glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_DEPTH_COMPONENT, SHADOW_WIDTH, SHADOW_HEIGHT, 4, 0, GL_DEPTH_COMPONENT, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    float borderColor[] = { 1.0f, 1.0f, 1.0f, 1.0f };
    glTexParameterfv(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_BORDER_COLOR, borderColor);
    glBindFramebuffer(GL_FRAMEBUFFER, m_depthMapFBO);
    glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, m_depthMapArray, 0, 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);

    // 2. Point Light Cubemaps
    glGenFramebuffers(1, &m_pointDepthMapFBO);
    glGenTextures(4, m_pointDepthMaps);
    for (unsigned int i = 0; i < 4; ++i) {
        glBindTexture(GL_TEXTURE_CUBE_MAP, m_pointDepthMaps[i]);
        for (unsigned int face = 0; face < 6; ++face) {
            glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + face, 0, GL_DEPTH_COMPONENT,
                POINT_SHADOW_RES, POINT_SHADOW_RES, 0, GL_DEPTH_COMPONENT, GL_FLOAT, NULL);
        }
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
    }

    glBindFramebuffer(GL_FRAMEBUFFER, m_pointDepthMapFBO);
    glFramebufferTexture(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, m_pointDepthMaps[0], 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void RenderProcess::InitDebug() {
    glGenVertexArrays(1, &m_DebugVAO);
    glGenBuffers(1, &m_DebugVBO);

    glBindVertexArray(m_DebugVAO);
    glBindBuffer(GL_ARRAY_BUFFER, m_DebugVBO);

    // Position attribute
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Mango::DebugLineVertex), (void*)0);

    // Color attribute
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Mango::DebugLineVertex), (void*)offsetof(Mango::DebugLineVertex, Color));

    glBindVertexArray(0);
}

void RenderProcess::GetLights(Stage& stage, std::vector<LightData>& outLights) {
    for (auto& [id, entity] : stage.GetEntities()) {
        auto* lightModule = entity->GetModule<LightModule>();
        if (!lightModule || !lightModule->enabled) continue;
        auto* transform = entity->GetModule<TransformModule>();
        if (!transform) continue;

        LightData light;
        light.type = static_cast<int>(lightModule->type);
        light.position = glm::vec3(transform->WorldMatrix[3]);

        glm::mat4 rotationMatrix = glm::mat4_cast(transform->GetRotation());
        light.direction = glm::normalize(glm::vec3(rotationMatrix * glm::vec4(0.0f, 0.0f, -1.0f, 0.0f)));

        light.color = lightModule->color;
        light.intensity = lightModule->intensity;
        light.constant = lightModule->constant;
        light.linear = lightModule->linear;
        light.quadratic = lightModule->quadratic;
        light.radius = lightModule->radius; // Ensure Radius is captured
        light.cutOff = glm::cos(glm::radians(lightModule->cutOff));
        light.outerCutOff = glm::cos(glm::radians(lightModule->outerCutOff));
        light.castShadows = lightModule->castShadows ? 1 : 0; // Point lights can cast shadows now!

        outLights.push_back(light);
        if (outLights.size() >= 4) break;
    }
}

void RenderProcess::Draw(Stage& stage, const glm::mat4& viewMatrix, const glm::mat4& projectionMatrix, const glm::vec3& cameraPos) {
    mViewMatrix = viewMatrix;
    mProjectionMatrix = projectionMatrix;

    std::vector<LightData> lights;
    GetLights(stage, lights);

    glm::mat4 lightSpaceMatrices[4] = { glm::mat4(1.0f), glm::mat4(1.0f), glm::mat4(1.0f), glm::mat4(1.0f) };

    GLint m_viewport[4];
    glGetIntegerv(GL_VIEWPORT, m_viewport);
    GLint currentFBO;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &currentFBO);

    // ==========================================
    // PASS 1A: DIR/SPOT SHADOW MAP RENDERING
    // ==========================================
    glViewport(0, 0, SHADOW_WIDTH, SHADOW_HEIGHT);
    glBindFramebuffer(GL_FRAMEBUFFER, m_depthMapFBO);
    m_shadowShader->Use();

    for (size_t i = 0; i < lights.size(); i++) {
        if (lights[i].castShadows == 1 && lights[i].type != 1) { // Dir/Spot Only
            glm::mat4 lightProjection, lightView;
            glm::vec3 lightCamPos = lights[i].position;

            if (lights[i].type == 0) {
                lightProjection = glm::ortho(-20.0f, 20.0f, -20.0f, 20.0f, 1.0f, 100.0f);
                lightCamPos -= lights[i].direction * 50.0f;
            }
            else {
                float fov = glm::acos(lights[i].outerCutOff) * 2.0f;
                lightProjection = glm::perspective(fov, (float)SHADOW_WIDTH / (float)SHADOW_HEIGHT, 0.1f, lights[i].radius);
            }

            glm::vec3 up = glm::vec3(0.0f, 1.0f, 0.0f);
            if (std::abs(glm::dot(lights[i].direction, up)) > 0.999f) up = glm::vec3(0.0f, 0.0f, 1.0f);

            lightView = glm::lookAt(lightCamPos, lightCamPos + lights[i].direction, up);
            lightSpaceMatrices[i] = lightProjection * lightView;

            glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, m_depthMapArray, 0, i);
            glClear(GL_DEPTH_BUFFER_BIT);

            m_shadowShader->SetMat4("uLightSpaceMatrix", lightSpaceMatrices[i]);

            for (auto& [id, entity] : stage.GetEntities()) {
                auto* render = entity->GetModule<RenderModule>();
                auto* transform = entity->GetModule<TransformModule>();
                if (render && render->visible && render->model) {
                    m_shadowShader->SetMat4("uModelMatrix", transform->WorldMatrix);
                    render->model->Draw(*m_shadowShader);
                }
            }
        }
    }

    // ==========================================
    // PASS 1B: POINT LIGHT CUBEMAP RENDERING
    // ==========================================
    glViewport(0, 0, POINT_SHADOW_RES, POINT_SHADOW_RES);
    glBindFramebuffer(GL_FRAMEBUFFER, m_pointDepthMapFBO);
    m_pointShadowShader->Use();

    for (size_t i = 0; i < lights.size(); i++) {
        if (lights[i].castShadows == 1 && lights[i].type == 1) { // Point Only
            glm::vec3 pos = lights[i].position;
            float farP = lights[i].radius; // Shadows stop calculating past the light's radius
            glm::mat4 shadowProj = glm::perspective(glm::radians(90.0f), 1.0f, 0.1f, farP);

            std::vector<glm::mat4> shadowTransforms;
            shadowTransforms.push_back(shadowProj * glm::lookAt(pos, pos + glm::vec3(1, 0, 0), glm::vec3(0, -1, 0)));
            shadowTransforms.push_back(shadowProj * glm::lookAt(pos, pos + glm::vec3(-1, 0, 0), glm::vec3(0, -1, 0)));
            shadowTransforms.push_back(shadowProj * glm::lookAt(pos, pos + glm::vec3(0, 1, 0), glm::vec3(0, 0, 1)));
            shadowTransforms.push_back(shadowProj * glm::lookAt(pos, pos + glm::vec3(0, -1, 0), glm::vec3(0, 0, -1)));
            shadowTransforms.push_back(shadowProj * glm::lookAt(pos, pos + glm::vec3(0, 0, 1), glm::vec3(0, -1, 0)));
            shadowTransforms.push_back(shadowProj * glm::lookAt(pos, pos + glm::vec3(0, 0, -1), glm::vec3(0, -1, 0)));

            glFramebufferTexture(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, m_pointDepthMaps[i], 0);
            glClear(GL_DEPTH_BUFFER_BIT);

            for (int j = 0; j < 6; ++j) {
                m_pointShadowShader->SetMat4("shadowMatrices[" + std::to_string(j) + "]", shadowTransforms[j]);
            }
            m_pointShadowShader->SetFloat("far_plane", farP);
            m_pointShadowShader->SetVec3("lightPos", pos);

            for (auto& [id, entity] : stage.GetEntities()) {
                auto* render = entity->GetModule<RenderModule>();
                auto* transform = entity->GetModule<TransformModule>();
                if (render && render->visible && render->model) {
                    m_pointShadowShader->SetMat4("uModelMatrix", transform->WorldMatrix);
                    render->model->Draw(*m_pointShadowShader);
                }
            }
        }
    }

    // ==========================================
    // PASS 2: NORMAL RENDERING
    // ==========================================
    glBindFramebuffer(GL_FRAMEBUFFER, currentFBO);
    glViewport(m_viewport[0], m_viewport[1], m_viewport[2], m_viewport[3]);

    for (auto& [id, entity] : stage.GetEntities()) {
        auto* transform = entity->GetModule<TransformModule>();
        auto* render = entity->GetModule<RenderModule>();
        if (!transform || !render || !render->visible || !render->model || !render->material) continue;

        auto& material = render->material;
        auto& model = render->model;
        auto& shader = material->shader;

        if (!shader) continue;
        shader->Use();

        shader->SetMat4("uMVP", mProjectionMatrix * mViewMatrix * transform->WorldMatrix);
        shader->SetMat4("uModelMatrix", transform->WorldMatrix);
        shader->SetVec3("viewPos", cameraPos);
        shader->SetInt("uLightCount", lights.size());

        for (size_t i = 0; i < lights.size(); i++) {
            std::string prefix = "uLights[" + std::to_string(i) + "].";
            shader->SetInt(prefix + "type", lights[i].type);
            shader->SetVec3(prefix + "position", lights[i].position);
            shader->SetVec3(prefix + "direction", lights[i].direction);
            shader->SetVec3(prefix + "color", lights[i].color);
            shader->SetFloat(prefix + "intensity", lights[i].intensity);
            shader->SetFloat(prefix + "constant", lights[i].constant);
            shader->SetFloat(prefix + "linear", lights[i].linear);
            shader->SetFloat(prefix + "quadratic", lights[i].quadratic);
            shader->SetFloat(prefix + "radius", lights[i].radius);
            shader->SetFloat(prefix + "cutOff", lights[i].cutOff);
            shader->SetFloat(prefix + "outerCutOff", lights[i].outerCutOff);
            shader->SetInt(prefix + "castShadows", lights[i].castShadows);

            shader->SetMat4("uLightSpaceMatrices[" + std::to_string(i) + "]", lightSpaceMatrices[i]);
        }

        MaterialData& data = material->data;
        shader->SetVec4("uAlbedoColor", glm::vec4(data.albedoColor[0], data.albedoColor[1], data.albedoColor[2], data.albedoColor[3]));
        shader->SetFloat("uMetallic", data.metallic);
        shader->SetFloat("uRoughness", data.roughness);
        shader->SetFloat("uAO", data.ao);
        shader->SetVec3("uEmissiveColor", glm::vec3(data.emissiveColor[0], data.emissiveColor[1], data.emissiveColor[2]));
        shader->SetFloat("uEmissiveStrength", data.emissiveStrength);

        shader->SetInt("uUseAlbedoTexture", data.useAlbedoTexture ? 1 : 0);
        shader->SetInt("uUseMetallicTexture", data.useMetallicTexture ? 1 : 0);
        shader->SetInt("uUseRoughnessTexture", data.useRoughnessTexture ? 1 : 0);
        shader->SetInt("uUseAOTexture", data.useAOTexture ? 1 : 0);
        shader->SetInt("uUseEmissiveTexture", data.useEmissiveTexture ? 1 : 0);

        // Bind Texture Array for Dir/Spot Shadows
        glActiveTexture(GL_TEXTURE7);
        glBindTexture(GL_TEXTURE_2D_ARRAY, m_depthMapArray);
        shader->SetInt("uShadowMap", 7);

        // Bind all 4 Cubemaps for Point Shadows dynamically
        for (int i = 0; i < 4; i++) {
            glActiveTexture(GL_TEXTURE8 + i);
            glBindTexture(GL_TEXTURE_CUBE_MAP, m_pointDepthMaps[i]);
            shader->SetInt("uPointShadowMaps[" + std::to_string(i) + "]", 8 + i);
        }

        material->Bind();
        model->Draw(*shader);
    }
}

void RenderProcess::DrawDebugGraphics(const glm::mat4& viewMatrix, const glm::mat4& projectionMatrix, Mango::DebugRenderer* debugRenderer) {
    if (!debugRenderer) return;

    const auto& lines = debugRenderer->GetLineVertices();
    if (lines.empty()) return;

    glDisable(GL_DEPTH_TEST); // Draw on top of models
    glLineWidth(2.0f);        // Optional: make the lines thicker/cleaner

    m_DebugLineShader->Use();
    m_DebugLineShader->SetMat4("u_ViewProjection", projectionMatrix * viewMatrix);

    glBindVertexArray(m_DebugVAO);
    glBindBuffer(GL_ARRAY_BUFFER, m_DebugVBO);

    // Upload only the lines Jolt sent to DrawLine
    glBufferData(GL_ARRAY_BUFFER, lines.size() * sizeof(Mango::DebugLineVertex), lines.data(), GL_DYNAMIC_DRAW);

    glDrawArrays(GL_LINES, 0, (GLsizei)lines.size());

    glBindVertexArray(0);
    glEnable(GL_DEPTH_TEST);
}