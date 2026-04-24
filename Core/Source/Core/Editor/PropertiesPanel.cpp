#include "PropertiesPanel.h"
#include "FileDialog.h"
#include "imgui.h"
#include "miniaudio.h"

#include "../Assets/MaterialLoader.h"
#include "../Assets/AssetManager.h"
#include "../Commands/LightCommand.h"
#include "../ECS/Stage.h"
#include "../ECS/Entity.h"
#include "../ECS/RenderModule.h"
#include "../ECS/TransformModule.h"
#include "../ECS/LightModule.h"
#include "../ECS/AudioModules.h"
#include "../ECS/CameraModule.h"
#include "../ECS//ScriptModule.h"
#include "../Graphics/Material.h"
#include "../Graphics/Shader.h"

#include <glm.hpp>
#include <gtc/quaternion.hpp>
#include <gtc/type_ptr.hpp>
#include <cstring>
#include <filesystem>
#include <algorithm>

namespace fs = std::filesystem;

PropertiesPanel::PropertiesPanel(Stage& stage,
    std::vector<EntityID>& selectedEntities,
    std::string& selectedAssetPath,
    std::shared_ptr<Shader> mainShader,
    AssetManager& assetManager,
    EntityID& entityPendingModelLoad,
    CommandHistory& commandHistory)
    : m_stage(stage)
    , m_selectedEntities(selectedEntities)
    , m_selectedAssetPath(selectedAssetPath)
    , m_mainShader(mainShader)
    , m_assetManager(assetManager)
    , m_entityPendingModelLoad(entityPendingModelLoad)
    , m_commandHistory(commandHistory) {
    initializeModuleOptions();
}

void PropertiesPanel::initializeModuleOptions() {
    m_availableModules.clear();

    // 1. SINGLETONS (Hide themselves from the menu once added)
    m_availableModules.push_back({
        "RigidBody",
        [](Entity* e) { e->AddModule<RigidBodyModule>(); },
        [](Entity* e) { return e->HasModule<RigidBodyModule>(); }, // Returns true if it exists, hiding it
        [](Entity* e) {}, // Specific removal is handled in Draw() now
        true
        });

    m_availableModules.push_back({
        "Render",
        [](Entity* e) { e->AddModule<RenderModule>(); },
        [](Entity* e) { return e->HasModule<RenderModule>(); },
        [](Entity* e) {},
        true
        });

    m_availableModules.push_back({
        "Audio Receiver",
        [](Entity* e) { e->AddModule<AudioReceiverModule>(); },
        [](Entity* e) { return e->HasModule<AudioReceiverModule>(); }, // Usually only 1 pair of ears per entity
        [](Entity* e) {},
        true
        });

    // 2. MULTIPLES ALLOWED (Always return false so they NEVER hide from the menu)
    m_availableModules.push_back({
        "Light",
        [](Entity* e) { e->AddModule<LightModule>(); },
        [](Entity* e) { return false; }, // Always false -> Can add infinitely!
        [](Entity* e) {},
        true
        });

    m_availableModules.push_back({
        "Box Collider",
        [](Entity* e) { e->AddModule<BoxColliderModule>(); },
        [](Entity* e) { return false; },
        [](Entity* e) {},
        true
        });

    m_availableModules.push_back({
        "Sphere Collider",
        [](Entity* e) { e->AddModule<SphereColliderModule>(); },
        [](Entity* e) { return false; },
        [](Entity* e) {},
        true
        });

    m_availableModules.push_back({
        "Capsule Collider",
        [](Entity* e) { e->AddModule<CapsuleColliderModule>(); },
        [](Entity* e) { return false; },
        [](Entity* e) {},
        true
        });

    m_availableModules.push_back({
        "Mesh Collider",
        [](Entity* e) { e->AddModule<MeshColliderModule>(); },
        [](Entity* e) { return e->HasModule<MeshColliderModule>(); },
        [](Entity* e) {},
        true
        });

    m_availableModules.push_back({
        "Audio Source",
        [](Entity* e) { e->AddModule<AudioSourceModule>(); },
        [](Entity* e) { return false; },
        [](Entity* e) {},
        true
        });

    m_availableModules.push_back({
        "Script",
        [](Entity* e) { e->AddModule<ScriptModule>(); },
        [](Entity* e) { return e->HasModule<ScriptModule>(); },
        [](Entity* e) { e->RemoveModuleInstance(e->GetModule<ScriptModule>()); },
        true
        });

    m_availableModules.push_back({
        "Camera",
        [](Entity* e) { e->AddModule<CameraModule>(); },
        [](Entity* e) { return e->HasModule<CameraModule>(); },
        [](Entity* e) {},
        true
        });
}

void PropertiesPanel::Draw() {
    ImGui::Begin(GetPanelName());

    // ==========================================================
    // 1. STATE RECONCILIATION
    // If the user clicked a new 3D Entity, close the Asset Inspector!
    // ==========================================================
    bool entitySelectionChanged = (m_selectedEntities.size() != m_lastSelectedEntityCount) ||
        (!m_selectedEntities.empty() && m_selectedEntities[0] != m_lastSelectedEntity);

    if (entitySelectionChanged && !m_selectedEntities.empty()) {
        m_selectedAssetPath = ""; // Clear the asset path to switch back to Entity mode
    }

    m_lastSelectedEntityCount = m_selectedEntities.size();
    m_lastSelectedEntity = m_selectedEntities.empty() ? INVALID_ENTITY_ID : m_selectedEntities[0];


    // ==========================================================
    // 2. DRAW ASSET INSPECTOR 
    // ==========================================================
    if (!m_selectedAssetPath.empty()) {
        drawAssetInspector();
        ImGui::End();
        return;
    }

    // ==========================================================
    // 3. DRAW ENTITY INSPECTOR
    // ==========================================================
    if (m_selectedEntities.empty()) {
        ImGui::Text("No selection.");
        ImGui::End();
        return;
    }

    Entity* entity = m_stage.GetEntity(m_selectedEntities[0]);
    if (!entity) {
        ImGui::End();
        return;
    }

    // --- ENTITY HEADER & NAME ---
    updateEntityNameBuffer(entity);
    if (ImGui::InputText("Name", m_entityNameBuffer, sizeof(m_entityNameBuffer))) {
        entity->SetName(m_entityNameBuffer);
    }

    drawAddModuleMenu(entity);
    ImGui::Separator();


    // ==========================================
    // 1. SINGLETON MODULES (Uses GetModule<T>)
    // ==========================================

    // Transform (Cannot be removed)
    if (auto* transform = entity->GetModule<TransformModule>()) {
        bool removeTransform = false;
        drawModuleHeader(entity, "Transform", false, [&]() { removeTransform = true; });

        // --- 1. POSITION ---
        glm::vec3 pos = transform->GetPosition();
        if (ImGui::DragFloat3("Position", glm::value_ptr(pos), 0.1f)) {
            transform->SetPosition(pos);
        }
        if (ImGui::IsItemActivated()) {
            m_dragInitialState = { transform->GetPosition(), transform->GetRotation(), transform->GetScale() };
        }
        if (ImGui::IsItemDeactivatedAfterEdit()) {
            TransformCommand::TransformData newData = { transform->GetPosition(), transform->GetRotation(), transform->GetScale() };

            // Wrap the single change in a vector!
            std::vector<TransformCommand::TransformChange> changes = {
                { entity->GetId(), m_dragInitialState, newData }
            };
            m_commandHistory.ExecuteCommand(std::make_unique<TransformCommand>(m_stage, changes));
        }

        // --- 2. ROTATION ---
        // Convert Quaternion to Euler degrees for the UI
        glm::vec3 eulerRot = glm::degrees(glm::eulerAngles(transform->GetRotation()));
        if (ImGui::DragFloat3("Rotation", glm::value_ptr(eulerRot), 0.5f)) {
            // Your SetRotation function already has an overload that takes degrees!
            transform->SetRotation(eulerRot);
        }
        if (ImGui::IsItemActivated()) {
            m_dragInitialState = { transform->GetPosition(), transform->GetRotation(), transform->GetScale() };
        }
        if (ImGui::IsItemDeactivatedAfterEdit()) {
            TransformCommand::TransformData newData = { transform->GetPosition(), transform->GetRotation(), transform->GetScale() };

            // Wrap the single change in a vector!
            std::vector<TransformCommand::TransformChange> changes = {
                { entity->GetId(), m_dragInitialState, newData }
            };
            m_commandHistory.ExecuteCommand(std::make_unique<TransformCommand>(m_stage, changes));
        }

        // --- 3. SCALE ---
        glm::vec3 scale = transform->GetScale();
        if (ImGui::DragFloat3("Scale", glm::value_ptr(scale), 0.1f)) {
            transform->SetScale(scale);
        }
        if (ImGui::IsItemActivated()) {
            m_dragInitialState = { transform->GetPosition(), transform->GetRotation(), transform->GetScale() };
        }
        if (ImGui::IsItemDeactivatedAfterEdit()) {
            TransformCommand::TransformData newData = { transform->GetPosition(), transform->GetRotation(), transform->GetScale() };

            // Wrap the single change in a vector!
            std::vector<TransformCommand::TransformChange> changes = {
                { entity->GetId(), m_dragInitialState, newData }
            };
            m_commandHistory.ExecuteCommand(std::make_unique<TransformCommand>(m_stage, changes));
        }

        ImGui::Separator();
    }

    // RigidBody
    if (auto* rb = entity->GetModule<RigidBodyModule>()) {
        drawModuleHeader(entity, "RigidBody", true, [entity, rb]() { entity->RemoveModuleInstance(rb); });

        const char* motionTypes[] = { "Static", "Kinematic", "Dynamic" };
        int currentMotion = static_cast<int>(rb->motionType);
        if (ImGui::Combo("Motion Type", &currentMotion, motionTypes, 3)) {
            rb->motionType = static_cast<MotionType>(currentMotion);
        }

        ImGui::DragFloat("Mass", &rb->mass, 0.1f, 0.0f);
        ImGui::DragFloat("Friction", &rb->friction, 0.05f, 0.0f, 1.0f);
        ImGui::DragFloat("Bounciness", &rb->restitution, 0.05f, 0.0f, 1.0f);
        ImGui::Checkbox("Continuous Collision (CCD)", &rb->useCCD);

        ImGui::SeparatorText("Constraints");
        ImGui::Checkbox("Freeze Rot X", &rb->freezeRotX); ImGui::SameLine();
        ImGui::Checkbox("Freeze Rot Y", &rb->freezeRotY); ImGui::SameLine();
        ImGui::Checkbox("Freeze Rot Z", &rb->freezeRotZ);
    }

// Render
    if (auto* render = entity->GetModule<RenderModule>()) {
        drawModuleHeader(entity, "Render", true, [entity, render]() { entity->RemoveModuleInstance(render); });

        if (!render->material) {
            render->material = std::make_shared<Material>();
            render->material->shader = m_mainShader;
            render->material->data.albedoColor = glm::vec4(1.0f);
        }

        ImGui::Checkbox("Visible", &render->visible);
        ImGui::Checkbox("Casts Shadows", &render->castsShadows);
        ImGui::Checkbox("Receives Shadows", &render->receivesShadows);

        std::string modelPath = render->model ? render->model->GetPath() : "";

        // Listen for "MODEL_ASSET"
        if (DrawAssetSlot("Model", "Model", "MODEL_ASSET", modelPath)) {
            if (!modelPath.empty()) {
                render->modelPath = modelPath; // <--- ADD THIS LINE!
                m_entityPendingModelLoad = entity->GetId();
                m_assetManager.loadAsset(modelPath);
            }
            else {
                render->model = nullptr;
                render->modelPath = ""; // <--- ADD THIS LINE!
            }
        }

        // NEW MATERIAL ASSET SLOT
        ImGui::SeparatorText("Material");
        std::string matPath = render->materialPath;
        if (DrawAssetSlot("Material", "Material", "MATERIAL_ASSET", matPath)) {
            render->materialPath = matPath;
            if (!matPath.empty()) {
                auto matData = MaterialLoader::loadMaterialData(matPath);
                if (matData.has_value()) {
                    render->material = std::make_shared<Material>();
                    render->material->shader = m_mainShader;
                    render->material->data = matData.value();
                    render->material->LoadTextures();
                }
            }
            else {
                render->material = nullptr; // Cleared slot
            }
        }

        // Quick-Edit Button
        if (!render->materialPath.empty() && render->material) {
            ImGui::Spacing();
            if (ImGui::CollapsingHeader("Material Properties", ImGuiTreeNodeFlags_DefaultOpen)) {
                // This calls your live helper function directly!
                drawMaterialUI(render->material->data, render->materialPath);
            }
        }
    }

    // Camera (Singleton)
    if (auto* camera = entity->GetModule<CameraModule>()) {
        drawModuleHeader(entity, "Camera", true, [entity, camera]() { entity->RemoveModuleInstance(camera); });

        ImGui::Checkbox("Primary Camera", &camera->isPrimary);
        ImGui::DragFloat("FOV", &camera->fov, 0.5f, 1.0f, 179.0f, "%.1f deg");
        ImGui::DragFloat("Near Plane", &camera->nearPlane, 0.1f, 0.001f, 100.0f);
        ImGui::DragFloat("Far Plane", &camera->farPlane, 10.0f, 1.0f, 10000.0f);

        ImGui::Separator();
    }

    // ==========================================
    // 2. MULTIPLE MODULES (Uses GetModules<T>)
    // ==========================================

    // ==========================================
    // LIGHT MODULE
    // ==========================================
    if (auto* light = entity->GetModule<LightModule>()) {
        bool removeLight = false;
        drawModuleHeader(entity, "Light", true, [&]() { removeLight = true; });

        // Helper lambda to cleanly track undo/redo for sliders
        auto trackLightChanges = [&]() {
            if (ImGui::IsItemActivated()) {
                m_lightInitialState = *light;
            }
            if (ImGui::IsItemDeactivatedAfterEdit()) {
                m_commandHistory.ExecuteCommand(std::make_unique<LightCommand>(
                    m_stage, entity->GetId(), m_lightInitialState, *light
                ));
            }
            };

        const char* lightTypes[] = { "Directional", "Point", "Spot" };
        int currentType = static_cast<int>(light->type);
        if (ImGui::Combo("Type", &currentType, lightTypes, IM_ARRAYSIZE(lightTypes))) {
            // Checkboxes and Combos trigger instantly, so we record manually before and after
            m_lightInitialState = *light;
            light->type = static_cast<LightType>(currentType);
            m_commandHistory.ExecuteCommand(std::make_unique<LightCommand>(m_stage, entity->GetId(), m_lightInitialState, *light));
        }

        bool enabled = light->enabled;
        if (ImGui::Checkbox("Enabled", &enabled)) {
            m_lightInitialState = *light;
            light->enabled = enabled;
            m_commandHistory.ExecuteCommand(std::make_unique<LightCommand>(m_stage, entity->GetId(), m_lightInitialState, *light));
        }

        bool castShadows = light->castShadows;
        if (ImGui::Checkbox("Cast Shadows", &castShadows)) {
            m_lightInitialState = *light;
            light->castShadows = castShadows;
            m_commandHistory.ExecuteCommand(std::make_unique<LightCommand>(m_stage, entity->GetId(), m_lightInitialState, *light));
        }

        ImGui::ColorEdit3("Color", glm::value_ptr(light->color));
        trackLightChanges(); // Automatically handles the click & drag for color!

        ImGui::DragFloat("Intensity", &light->intensity, 0.1f, 0.0f, 100.0f);
        trackLightChanges();

        if (light->type == LightType::Point || light->type == LightType::Spot) {
            ImGui::DragFloat("Radius", &light->radius, 0.1f, 0.1f, 1000.0f);
            trackLightChanges();
        }

        if (light->type == LightType::Spot) {
            ImGui::DragFloat("Inner CutOff", &light->cutOff, 0.5f, 0.0f, light->outerCutOff);
            trackLightChanges();
            ImGui::DragFloat("Outer CutOff", &light->outerCutOff, 0.5f, light->cutOff, 90.0f);
            trackLightChanges();
        }

        if (removeLight) {
            entity->RemoveModuleInstance(light);
        }
        ImGui::Separator();
    }

    // BOX COLLIDERS
    int boxIndex = 0;
    for (auto* box : entity->GetModules<BoxColliderModule>()) {
        ImGui::PushID(boxIndex++);
        drawModuleHeader(entity, "Box Collider", true, [entity, box]() { entity->RemoveModuleInstance(box); });

        ImGui::DragFloat3("Half Extents", &box->halfExtents[0], 0.1f, 0.01f);
        ImGui::DragFloat3("Offset", &box->offset[0], 0.1f);
        ImGui::Checkbox("Is Sensor", &box->isSensor);
        ImGui::PopID();
    }

    // SPHERE COLLIDERS
    int sphereIndex = 0;
    for (auto* sphere : entity->GetModules<SphereColliderModule>()) {
        ImGui::PushID(sphereIndex++);
        drawModuleHeader(entity, "Sphere Collider", true, [entity, sphere]() { entity->RemoveModuleInstance(sphere); });

        ImGui::DragFloat("Radius", &sphere->radius, 0.1f, 0.01f);
        ImGui::DragFloat3("Offset", &sphere->offset[0], 0.1f);
        ImGui::Checkbox("Is Sensor", &sphere->isSensor);
        ImGui::PopID();
    }

    // CAPSULE COLLIDERS
    int capsuleIndex = 0;
    for (auto* capsule : entity->GetModules<CapsuleColliderModule>()) {
        ImGui::PushID(capsuleIndex++);
        drawModuleHeader(entity, "Capsule Collider", true, [entity, capsule]() { entity->RemoveModuleInstance(capsule); });

        ImGui::DragFloat("Radius", &capsule->radius, 0.1f, 0.01f);
        ImGui::DragFloat("Half Height", &capsule->halfHeight, 0.1f, 0.01f);
        ImGui::DragFloat3("Offset", &capsule->offset[0], 0.1f);
        ImGui::Checkbox("Is Horizontal", &capsule->isHorizontal);
        ImGui::Checkbox("Is Sensor", &capsule->isSensor);
        ImGui::PopID();
    }

    // MESH COLLIDERS
    int meshIndex = 0;
    for (auto* meshCol : entity->GetModules<MeshColliderModule>()) {
        ImGui::PushID(meshIndex++);
        drawModuleHeader(entity, "Mesh Collider", true, [entity, meshCol]() { entity->RemoveModuleInstance(meshCol); });

        ImGui::Checkbox("Is Sensor", &meshCol->isSensor);
        ImGui::TextDisabled("Note: Mesh Colliders should only be used\nwith Static Motion Types.");

        ImGui::PopID();
    }

    // AUDIO SOURCES
    int audioIndex = 0;
    for (auto* source : entity->GetModules<AudioSourceModule>()) {
        ImGui::PushID(audioIndex++);
        drawModuleHeader(entity, "Audio Source", true, [entity, source]() { entity->RemoveModuleInstance(source); });

        if (DrawAssetSlot("Audio File", "Audio", "SOUND_ASSET", source->audioFilePath)) {
            m_assetManager.loadAsset(source->audioFilePath);
        }

        ImGui::DragFloat("Volume", &source->volume, 0.05f, 0.0f, 5.0f);
        ImGui::DragFloat("Pitch", &source->pitch, 0.05f, 0.1f, 3.0f);
        ImGui::Checkbox("Loop", &source->loop);
        ImGui::Checkbox("Play on Awake", &source->playOnAwake);

        ImGui::Checkbox("Spatial Audio", &source->isSpatial);
        if (source->isSpatial) {
            ImGui::DragFloat("Min Distance", &source->minDistance, 0.1f, 0.0f);
            ImGui::DragFloat("Max Distance", &source->maxDistance, 0.1f, 0.0f);
        }
        ImGui::PopID();
    }

    // --- SCRIPT MODULE UI ---
    if (auto* script = entity->GetModule<ScriptModule>()) {
        bool removeScript = false;
        drawModuleHeader(entity, "Script", true, [&]() { removeScript = true; });

        // Reuse the exact same asset-slot pattern as Model, Audio, Material, etc.
        if (DrawAssetSlot("Script File", "Script", "SCRIPT_ASSET", script->scriptPath)) {
            // scriptPath is now updated by DrawAssetSlot directly via the ref.
            // No additional loading needed — ScriptProcess reads it on RuntimeStart.
        }

        ImGui::Spacing();
        if (script->hasStarted) {
            ImGui::TextColored(ImVec4(0.2f, 0.9f, 0.2f, 1.0f), "Status: Running");
        }
        else {
            ImGui::TextColored(ImVec4(0.6f, 0.6f, 0.6f, 1.0f), "Status: Stopped");
        }

        ImGui::Spacing();
        ImGui::Separator();

        if (removeScript) {
            entity->RemoveModuleInstance(script);
        }
    }

    ImGui::End();
}

bool PropertiesPanel::DrawAssetSlot(const char* label, const char* displayType, const char* payloadID, std::string& assetPath) {
    bool valueChanged = false;

    ImGui::Text("%s", label);
    ImGui::SameLine(100.0f);

    std::string displayPath = assetPath.empty() ? std::string("[ Drop / Click for ") + displayType + " ]" : assetPath;

    char dummyBuffer[256];
    strncpy(dummyBuffer, displayPath.c_str(), sizeof(dummyBuffer));

    ImGui::PushItemWidth(-1);
    ImGui::InputText((std::string("##") + label).c_str(), dummyBuffer, sizeof(dummyBuffer), ImGuiInputTextFlags_ReadOnly);
    ImGui::PopItemWidth();

    // ---> NEW: Click the text box to open the popup list! <---
    if (ImGui::IsItemClicked()) {
        ImGui::OpenPopup((std::string("SelectAsset_") + label).c_str());
    }

    if (ImGui::BeginDragDropTarget()) {
        if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(payloadID)) {
            assetPath = (const char*)payload->Data;
            valueChanged = true;
        }
        ImGui::EndDragDropTarget();
    }

    // ---> NEW: The File Scanner Popup Menu <---
    if (ImGui::BeginPopup((std::string("SelectAsset_") + label).c_str())) {
        ImGui::TextDisabled("Select %s", displayType);
        ImGui::Separator();

        auto scanDir = [&](const std::string& dir) {
            if (!std::filesystem::exists(dir)) return;
            for (const auto& entry : std::filesystem::recursive_directory_iterator(dir)) {
                if (entry.is_regular_file()) {
                    std::string ext = entry.path().extension().string();
                    if (!ext.empty()) ext = ext.substr(1);
                    std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);

                    std::string pid(payloadID);
                    bool match = false;
                    if (pid == "MODEL_ASSET") match = (ext == "gltf" || ext == "glb" || ext == "obj" || ext == "fbx");
                    else if (pid == "TEXTURE_ASSET") match = (ext == "png" || ext == "jpg" || ext == "jpeg" || ext == "bmp" || ext == "tga");
                    else if (pid == "SOUND_ASSET") match = (ext == "wav" || ext == "mp3" || ext == "ogg");
                    else if (pid == "MATERIAL_ASSET") match = (ext == "mat" || ext == "material" || ext == "json");
                    else if (pid == "SCRIPT_ASSET") match = (ext == "lua");

                    if (match) {
                        std::string p = entry.path().string();
                        std::replace(p.begin(), p.end(), '\\', '/'); // Standardize slashes

                        // THE FIX: Combine the Filename (visible) with the Full Path (hidden ID)
                        std::string uniqueLabel = entry.path().filename().string() + "##" + p;

                        if (ImGui::Selectable(uniqueLabel.c_str())) {
                            assetPath = p;
                            valueChanged = true;
                        }
                        if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", p.c_str());
                    }
                }
            }
            };

        // Scan both standard folders
        scanDir("assets");

        ImGui::Separator();
        if (ImGui::Selectable("None / Clear")) {
            assetPath = "";
            valueChanged = true;
        }

        ImGui::EndPopup();
    }

    return valueChanged;
}

// ---------------------------------------------------------
// Original Helper Functions Kept Intact Below
// ---------------------------------------------------------

void PropertiesPanel::drawAddModuleMenu(Entity* entity) {
    bool hasAddableModules = false;
    for (const auto& moduleOption : m_availableModules) {
        if (!moduleOption.hasFunction(entity)) {
            hasAddableModules = true;
            break;
        }
    }

    if (!hasAddableModules) {
        ImGui::TextDisabled("All modules added");
        return;
    }

    if (ImGui::Button("Add Module", ImVec2(-1, 0))) ImGui::OpenPopup("AddModulePopup");

    if (ImGui::BeginPopup("AddModulePopup")) {
        ImGui::SeparatorText("Available Modules");
        for (const auto& moduleOption : m_availableModules) {
            if (!moduleOption.hasFunction(entity)) {
                if (ImGui::MenuItem(moduleOption.name.c_str())) moduleOption.addFunction(entity);
            }
        }
        ImGui::EndPopup();
    }
}

void PropertiesPanel::updateEntityNameBuffer(Entity* entity) {
    if (!entity) return;
    strncpy(m_entityNameBuffer, entity->GetName().c_str(), sizeof(m_entityNameBuffer) - 1);
    m_entityNameBuffer[sizeof(m_entityNameBuffer) - 1] = '\0';
}

void PropertiesPanel::drawModuleHeader(Entity* entity, const std::string& moduleName, bool canRemove, std::function<void()> removeFunction) {
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(4, 4));
    const float buttonWidth = 60.0f;
    const float spacing = 8.0f;

    ImGui::AlignTextToFramePadding();
    ImGui::Text("%s", moduleName.c_str());

    if (canRemove) {
        ImGui::SameLine(ImGui::GetContentRegionAvail().x - buttonWidth + spacing);
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.8f, 0.2f, 0.2f, 0.6f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.9f, 0.3f, 0.3f, 0.8f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.7f, 0.1f, 0.1f, 1.0f));

        std::string buttonLabel = "Remove##" + moduleName;
        if (ImGui::Button(buttonLabel.c_str(), ImVec2(buttonWidth, 0))) {
            if (removeFunction) removeFunction();
        }
        ImGui::PopStyleColor(3);
    }
    ImGui::PopStyleVar();
    ImGui::Spacing();
}

void PropertiesPanel::drawAssetInspector() {
    std::string ext = m_selectedAssetPath.substr(m_selectedAssetPath.find_last_of('.') + 1);
    std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);

    if (ext == "mat" || ext == "material" || ext == "json") {
        auto matDataOpt = MaterialLoader::loadMaterialData(m_selectedAssetPath);
        if (!matDataOpt) return;

        MaterialData data = matDataOpt.value();

        ImGui::SeparatorText("Material Inspector");
        drawMaterialUI(data, m_selectedAssetPath); // <--- DELEGATES TO OUR NEW FUNCTION
    }
    else {
        ImGui::TextWrapped("Asset properties for '%s' are not editable yet.", m_selectedAssetPath.c_str());
    }
}

void PropertiesPanel::drawMaterialUI(MaterialData& data, const std::string& savePath) {
    bool changed = false;

    char nameBuffer[128];
    strncpy(nameBuffer, data.name.c_str(), sizeof(nameBuffer) - 1);
    if (ImGui::InputText("Name##MatAsset", nameBuffer, sizeof(nameBuffer))) {
        data.name = nameBuffer;
        changed = true;
    }

    if (ImGui::DragFloat2("UV Tiling", glm::value_ptr(data.uvTiling), 0.1f)) changed = true;

    if (ImGui::Checkbox("Double Sided", &data.doubleSided)) changed = true;

    if (ImGui::Checkbox("Enable Alpha Cutout", &data.useAlphaCutoff)) changed = true;
    if (data.useAlphaCutoff) {
        ImGui::Indent();
        if (ImGui::SliderFloat("Alpha Cutoff Threshold", &data.alphaCutoff, 0.0f, 1.0f)) changed = true;
        ImGui::Unindent();
    }

    ImGui::Separator();

    if (ImGui::CollapsingHeader("Albedo", ImGuiTreeNodeFlags_DefaultOpen)) {
        if (ImGui::ColorEdit4("Color##Albedo", &data.albedoColor[0])) changed = true;
        std::string t = data.albedoTexture;
        if (DrawAssetSlot("Albedo Map", "Texture", "TEXTURE_ASSET", t)) { data.albedoTexture = t; data.useAlbedoTexture = !t.empty(); changed = true; }
    }
    if (ImGui::CollapsingHeader("Normal", ImGuiTreeNodeFlags_DefaultOpen)) {
        if (ImGui::SliderFloat("Strength##Normal", &data.normalStrength, 0.0f, 2.0f)) changed = true;
        std::string t = data.normalTexture;
        if (DrawAssetSlot("Normal Map", "Texture", "TEXTURE_ASSET", t)) { data.normalTexture = t; data.useNormalTexture = !t.empty(); changed = true; }
    }
    if (ImGui::CollapsingHeader("Metallic & Roughness", ImGuiTreeNodeFlags_DefaultOpen)) {
        if (ImGui::SliderFloat("Metallic", &data.metallic, 0.0f, 1.0f)) changed = true;
        std::string m = data.metallicTexture;
        if (DrawAssetSlot("Metallic Map", "Texture", "TEXTURE_ASSET", m)) { data.metallicTexture = m; data.useMetallicTexture = !m.empty(); changed = true; }
        if (ImGui::SliderFloat("Roughness", &data.roughness, 0.0f, 1.0f)) changed = true;
        std::string r = data.roughnessTexture;
        if (DrawAssetSlot("Roughness Map", "Texture", "TEXTURE_ASSET", r)) { data.roughnessTexture = r; data.useRoughnessTexture = !r.empty(); changed = true; }
    }
    if (ImGui::CollapsingHeader("Emissive", ImGuiTreeNodeFlags_DefaultOpen)) {
        if (ImGui::ColorEdit3("Color##Emissive", &data.emissiveColor[0])) changed = true;
        if (ImGui::SliderFloat("Strength##Emi", &data.emissiveStrength, 0.0f, 10.0f)) changed = true;
        std::string t = data.emissiveTexture;
        if (DrawAssetSlot("Emissive Map", "Texture", "TEXTURE_ASSET", t)) { data.emissiveTexture = t; data.useEmissiveTexture = !t.empty(); changed = true; }
    }

    if (changed) {
        MaterialLoader::saveMaterial(savePath, data);

        // Loop through the live stage and instantly update ANY object using this material!
        for (auto& [id, ent] : m_stage.GetEntities()) {
            if (!ent) continue;
            if (auto* r = ent->GetModule<RenderModule>()) {
                if (r->materialPath == savePath && r->material) {
                    r->material->data = data;
                    r->material->LoadTextures();
                }
            }
        }
    }
}