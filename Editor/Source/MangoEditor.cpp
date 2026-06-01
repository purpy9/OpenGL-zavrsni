#include "MangoEditor.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "ImGuizmo.h"

#include "Core/Assets/ModelLoader.h"
#include "Core/Assets/ImageLoader.h"
#include "Core/Assets/AudioLoader.h"
#include "Core/Assets/MaterialLoader.h"
#include "Core/Assets/AssetEvents.h"
#include "Core/Assets/AssetBrowserPanel.h"
#include "Core/Assets/StageSerializer.h"
#include "Core/Assets/PrefabSerializer.h"
#include "Core/ECS/LightModule.h"
#include "Core/ECS/RenderModule.h"
#include "Core/ECS/CameraModule.h"
#include "Core/ECS/ScriptGlue.h"
#include "Core/Editor/ConsolePanel.h"
#include "Core/Editor/HierarchyPanel.h"
#include "Core/Editor/PropertiesPanel.h"
#include "Core/Editor/ViewportPanel.h"
#include <Core/Engine/Logger.h>
#include "Core/Graphics/Shader.h"
#include "Core/Graphics/Model.h"
#include "Core/Graphics/Framebuffer.h"
#include "Core/Graphics/GridRenderer.h"
#include "Core/System/TransformProcess.h"
#include "Core/System/RenderProcess.h"
#include "Core/System/PhysicsProcess.h"
#include "Core/System/ScriptProcess.h"

#include <iostream>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <glaze/glaze.hpp>

namespace fs = std::filesystem;

static MangoEditor* s_Instance = nullptr;

static void StaticOnModelLoaded(const AssetLoadedEvent<ModelAsset>& event) {
    if (s_Instance) {
        s_Instance->OnModelLoaded(event);
    }
}

MangoEditor::MangoEditor()
    : Mango::Application("Mango Editor", 1280, 720),
    m_EditorCamera(glm::vec3(0.0f, 0.0f, 15.0f)),
    m_AssetManager(m_EventBus)
{
    s_Instance = this;
}

MangoEditor::~MangoEditor() {
    s_Instance = nullptr;
}

void MangoEditor::OnInit() {
    // 1. Initialize Render Systems (Safe to do here because OpenGL context is ready)
    m_ViewportFBO = std::make_unique<Framebuffer>(m_Width, m_Height);
    m_GameFBO = std::make_unique<Framebuffer>(m_Width, m_Height);
    m_GridRenderer = std::make_unique<GridRenderer>();
    m_TransformProcess = std::make_unique<TransformProcess>();
    m_RenderProcess = std::make_unique<RenderProcess>();
    m_AudioProcess = std::make_unique<AudioProcess>();
    m_AudioProcess->Init();
    m_PhysicsProcess = std::make_unique<PhysicsProcess>();
    m_PhysicsProcess->Init();
    m_ScriptProcess = std::make_unique<ScriptProcess>();

    m_MainShader = std::make_shared<Shader>("resources/shaders/lit_vert.glsl", "resources/shaders/lit_frag.glsl");
    m_SolidColorShader = std::make_shared<Shader>("resources/shaders/solid_vert.glsl", "resources/shaders/solid_frag.glsl");
    m_OutlineShader = std::make_shared<Shader>("resources/shaders/outline_composite_vert.glsl", "resources/shaders/outline_composite_frag.glsl");
    m_PickingShader = std::make_shared<Shader>("resources/shaders/picking_vert.glsl", "resources/shaders/picking_frag.glsl");

    if (std::filesystem::exists("projectsettings.json")) {
        std::string buffer;
        auto error = glz::read_file_json(m_ProjectSettings, "projectsettings.json", buffer);
        if (!error) MANGO_CORE_INFO << "Project Settings loaded successfully!" << "\n";
    }

    GenerateVSCodeWorkspace();

    // 2. Initialize Asset System
    MANGO_CORE_INFO << "--- Registering Asset Loaders ---" << "\n";
    m_AssetManager.registerLoader(std::make_unique<GltfLoader>());
    m_AssetManager.registerLoader(std::make_unique<ObjLoader>());
    m_AssetManager.registerLoader(std::make_unique<FbxLoader>());
    m_AssetManager.registerLoader(std::make_unique<ImageLoader>());
    m_AssetManager.registerLoader(std::make_unique<MaterialLoader>());
    m_AssetManager.registerLoader(std::make_unique<AudioLoader>());

    m_EventBus.Subscribe<AssetLoadedEvent<ModelAsset>>(nullptr, StaticOnModelLoaded);
    m_EventBus.Subscribe<SceneLoadEvent>(this, [this](const SceneLoadEvent& e) { OnSceneLoad(e); });
    m_EventBus.Subscribe<PrefabEditEvent>(this, [this](const PrefabEditEvent& e) { OnPrefabEdit(e); });
    m_EventBus.Subscribe<AssetSelectedEvent>(this, [this](const AssetSelectedEvent& e) { OnAssetSelected(e); });

    std::filesystem::create_directories("assets");
    if (!std::filesystem::exists("assets/Default_Lit.mat")) {
        MaterialData defaultLit;
        defaultLit.name = "Default_Lit";
        defaultLit.albedoColor = glm::vec4(0.8f, 0.8f, 0.8f, 1.0f);
        MaterialLoader::saveMaterial("assets/Default_Lit.mat", defaultLit);
    }

    MANGO_CORE_INFO << "--- Registration Complete ---" << "\n";

    // 3. Start Background Asset Collection
    if (!m_AssetsPreloaded) {
        m_IsLoadingAssets = true;
        MANGO_CORE_INFO << "--- Collecting Assets ---" << "\n";

        CollectAssetsRecursive("assets");
        CollectAssetsRecursive("resources/models");

        m_TotalAssetsToLoad = m_LoadingState.assetsToLoad.size();
        m_AssetsLoaded = 0;

        MANGO_CORE_INFO << "--- Found " << m_TotalAssetsToLoad << " assets to load ---" << "\n";
    }
}

void MangoEditor::OnUpdate(float deltaTime) {
    if (m_IsLoadingAssets) {
        if (LoadAssetsIncremental()) {
            MANGO_CORE_INFO << "--- Asset Preload Complete ---" << "\n";
            m_AssetsPreloaded = true;
            m_IsLoadingAssets = false;

            // Register Panels only after assets are loaded
            m_PanelManager.RegisterPanel("hierarchy",
                std::make_unique<HierarchyPanel>(m_Stage, m_SelectedEntities, m_MainShader, m_AssetManager,
                    m_EntityPendingModelLoad, m_CommandHistory));
            m_PanelManager.RegisterPanel("properties",
                std::make_unique<PropertiesPanel>(m_Stage, m_SelectedEntities, m_SelectedAssetPath,
                    m_MainShader, m_AssetManager, m_EntityPendingModelLoad, m_CommandHistory));
            m_PanelManager.RegisterPanel("viewport",
                std::make_unique<ViewportPanel>(m_Stage, *m_ViewportFBO, *m_RenderProcess, *m_PhysicsProcess,
                    *m_GridRenderer, m_EditorCamera, m_MainShader, m_SolidColorShader, m_OutlineShader, m_PickingShader, m_AssetManager,
                    m_SelectedEntities, m_EntityPendingModelLoad, m_CurrentTool, m_ShowGrid, m_GridThickness, m_ProjectSettings, m_CommandHistory));
            m_PanelManager.RegisterPanel("assetBrowser",
                std::make_unique<AssetBrowserPanel>(m_AssetManager, m_EventBus));
            m_PanelManager.RegisterPanel("console", std::make_unique<ConsolePanel>());
            m_PanelManager.RegisterPanel("Game", std::make_unique<GamePanel>(m_Stage, *m_GameFBO, *m_RenderProcess, m_ProjectSettings));

            InitStage();

            // Load Settings from JSON if it exists
            if (std::filesystem::exists("projectsettings.json")) {
                std::string buffer;
                auto error = glz::read_file_json(m_ProjectSettings, "projectsettings.json", buffer);
                if (!error) MANGO_CORE_INFO << "Project Settings loaded successfully!" << "\n";
            }

            if (m_ProjectSettings.graphics.sunEntityID == 0) {
                for (auto& [id, entity] : m_Stage.GetEntities()) {
                    if (!entity) continue;
                    if (auto* light = entity->GetModule<LightModule>()) {
                        if (light->type == LightType::Directional) {
                            m_ProjectSettings.graphics.sunEntityID = id;
                            MANGO_CORE_INFO << "Auto-Assigned Sun to Entity " << id << "\n";
                            break;
                        }
                    }
                }
            }

            for (auto& [id, entity] : m_Stage.GetEntities()) {
                if (!entity) continue;

                if (auto* render = entity->GetModule<RenderModule>()) {
                    if (!render->modelPath.empty() && render->model == nullptr) {
                        if (m_ModelCache.find(render->modelPath) != m_ModelCache.end()) {
                            render->model = m_ModelCache[render->modelPath];
                        }
                    }

                    if (render->material == nullptr) {
                        render->material = std::make_shared<Material>();
                        render->material->shader = m_MainShader;
                        render->material->data.albedoColor = glm::vec4(1.0f);

                        if (!render->materialPath.empty()) {
                            auto matData = MaterialLoader::loadMaterialData(render->materialPath);
                            if (matData.has_value()) {
                                render->material->data = matData.value();
                                render->material->LoadTextures();
                            }
                        }
                    }
                }
            }
        }
    }
    else {
        m_AssetManager.Update();

        if (Panel* gamePanel = m_PanelManager.GetPanel("Game")) {
            m_IsGameWindowFocused = static_cast<GamePanel*>(gamePanel)->IsFocused();
        }

        ScriptGlue::SetGameFocused(m_IsGameWindowFocused);

        // 1. Bake UI Gizmo changes into the world matrix before Physics
        m_TransformProcess->Update(m_Stage, deltaTime);

        m_PhysicsAccumulator += deltaTime;
        if (m_PhysicsAccumulator > 0.25f) m_PhysicsAccumulator = 0.25f;

        while (m_PhysicsAccumulator >= m_ProjectSettings.physics.fixedTimeStep) {
            m_PhysicsProcess->SetGravity(m_ProjectSettings.physics.gravity);

            m_PhysicsProcess->Update(m_Stage, m_ProjectSettings.physics.fixedTimeStep,
                m_ProjectSettings.physics.collisionSteps, m_currentStageState == StageState::Play);
            m_PhysicsAccumulator -= m_ProjectSettings.physics.fixedTimeStep;
        }

        if (m_currentStageState == StageState::Play) {
            m_ScriptProcess->Update(m_Stage, deltaTime);
        }

        // 2. CRITICAL FIX: Bake Physics & Script changes! 
        // This ensures child objects (like Cameras) instantly follow their physics parents without stuttering.
        m_TransformProcess->Update(m_Stage, deltaTime);

        // Normal Editor Loop Updates
        m_AudioProcess->Update(m_Stage, m_EditorCamera.GetPosition(), m_EditorCamera.GetFront(), m_EditorCamera.GetUp());

        m_PhysicsProcess->DrawDebugColliders(m_Stage, m_SelectedEntities);
        DrawLightGizmos(m_Stage, m_SelectedEntities, m_PhysicsProcess->GetDebugRenderer());
        DrawCameraGizmos(m_Stage, m_SelectedEntities, m_PhysicsProcess->GetDebugRenderer());

        bool forceAbort = ImGuizmo::IsUsing() || ImGuizmo::IsOver();
        bool isViewportHovered = false;

        if (Panel* vpPanel = m_PanelManager.GetPanel("viewport")) {
            isViewportHovered = static_cast<ViewportPanel*>(vpPanel)->IsHovered();
        }

        // 3. CRITICAL FIX: Prevent Editor Camera from moving while Game Panel is focused
        if (m_IsGameWindowFocused) {
            isViewportHovered = false;
            forceAbort = true;
        }

        m_EditorCamera.UpdateInput(glfwGetCurrentContext(), deltaTime, isViewportHovered, forceAbort);

        if (!m_IsGameWindowFocused) {
            ProcessToolShortcuts();
            ProcessClipboardShortcuts();
            ProcessUndoRedoShortcuts();
            ProcessSelectionShortcuts();
        }
    }
}

void MangoEditor::OnUIRender() {
    if (m_IsLoadingAssets) {
        DrawLoadingScreen();
    }
    else {
        CreateDockspace();
        CreateMainMenuBar();
        CreateToolbar();
        DrawProjectSettingsWindow();
        m_PanelManager.DrawAllPanels();
    }
}

void MangoEditor::OnShutdown() {
    m_ModelCache.clear();
    m_AudioProcess->Shutdown();
    m_PhysicsProcess->Clear();
    m_PhysicsProcess->Shutdown();

    if (m_ScriptProcess)
        m_ScriptProcess->OnRuntimeStop();

    m_Stage.Clear();
}

void MangoEditor::InitStage() {
    //default light (sun)
    Entity* defaultLight = m_Stage.CreateEntity("Default Light");

    auto& lightModule = defaultLight->AddModule<LightModule>();
    lightModule.type = LightType::Directional;
    lightModule.color = glm::vec3(1.0f, 1.0f, 1.0f);
    lightModule.intensity = 1.0f;
    lightModule.constant = 1.0f;
    lightModule.linear = 0.09f;
    lightModule.quadratic = 0.032f;
    lightModule.enabled = true;

    auto* lightTransform = defaultLight->GetModule<TransformModule>();
    lightTransform->SetPosition(glm::vec3(0.0f, 0.0f, 0.0f));
    lightTransform->SetRotation(glm::vec3(-90.0f, 0.0f, 0.0f));


    // default camera
    Entity* defaultCamera = m_Stage.CreateEntity("Default Camera");

    auto& cameraModule = defaultCamera->AddModule<CameraModule>();

    auto* cameraTransform = defaultCamera->GetModule<TransformModule>();
    cameraTransform->SetRotation(glm::vec3(90.0f, 0.0f, 0.0f));

}

// ==============================================================================
// Asset & Event Handling
// ==============================================================================

void MangoEditor::CollectAssetsRecursive(const std::string& directory) {
    try {
        if (!fs::exists(directory)) return;

        for (const auto& entry : fs::recursive_directory_iterator(directory)) {
            if (fs::is_regular_file(entry)) {
                std::string path = entry.path().string();
                std::string ext = path.substr(path.find_last_of('.') + 1);
                std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);

                bool isModel = (ext == "gltf" || ext == "glb" || ext == "obj" || ext == "fbx");
                bool isTexture = (ext == "png" || ext == "jpg" || ext == "jpeg" || ext == "bmp" || ext == "tga");
                bool isSound = (ext == "wav" || ext == "mp3" || ext == "ogg");

                if (isModel || isTexture || isSound) {
                    m_LoadingState.assetsToLoad.push_back(path);
                }
            }
        }
    }
    catch (const fs::filesystem_error& e) {
        std::cerr << "Error collecting assets: " << e.what() << "\n";
    }
}

bool MangoEditor::LoadAssetsIncremental() {
    if (m_LoadingState.currentIndex >= m_LoadingState.assetsToLoad.size()) {
        m_LoadingState.isComplete = true;
        return true;
    }

    int assetsLoadedThisFrame = 0;
    while (m_LoadingState.currentIndex < m_LoadingState.assetsToLoad.size() &&
        assetsLoadedThisFrame < m_LoadingState.assetsPerFrame) {

        const std::string& path = m_LoadingState.assetsToLoad[m_LoadingState.currentIndex];
        m_CurrentAssetLoading = path;

        MANGO_CORE_INFO << "Preloading asset [" << (m_LoadingState.currentIndex + 1) << "/"
            << m_LoadingState.assetsToLoad.size() << "]: " << path << "\n";

        m_AssetManager.loadAssetAsync(path);

        m_LoadingState.currentIndex++;
        assetsLoadedThisFrame++;
        m_AssetsLoaded = m_LoadingState.currentIndex;
    }
    return false;
}

void MangoEditor::OnModelLoaded(const AssetLoadedEvent<ModelAsset>& event) {
    // 1. GUARANTEE THE PATH IS CLEAN!
    std::string cleanPath = event.asset->path;
    std::replace(cleanPath.begin(), cleanPath.end(), '\\', '/');

    MANGO_CORE_INFO << "EVENT: Model data received for: " << cleanPath << "\n";

    // 2. Ensure the model is generated and stored in the cache using the clean path!
    if (m_ModelCache.find(cleanPath) == m_ModelCache.end()) {
        auto renderableModel = std::make_shared<Model>(event.asset);
        m_ModelCache[cleanPath] = renderableModel;
    }

    auto loadedModel = m_ModelCache[cleanPath];

    // 3. FALLBACK: For single drag-and-drops directly into the Viewport
    if (m_EntityPendingModelLoad != INVALID_ENTITY_ID) {
        Entity* entity = m_Stage.GetEntity(m_EntityPendingModelLoad);
        if (entity && entity->HasModule<RenderModule>()) {
            auto* render = entity->GetModule<RenderModule>();
            render->model = loadedModel;
            render->modelPath = cleanPath; // Force standardized path!

            if (render->material == nullptr) {

                // IF BLANK: Auto-assign the default material!
                if (render->materialPath.empty()) {
                    render->materialPath = "assets/Default_Lit.mat";
                }

                std::string matCleanPath = render->materialPath;
                std::replace(matCleanPath.begin(), matCleanPath.end(), '\\', '/');

                auto matData = MaterialLoader::loadMaterialData(matCleanPath);
                if (matData.has_value()) {
                    render->material = std::make_shared<Material>();
                    render->material->shader = m_MainShader;
                    render->material->data = matData.value();
                    render->material->LoadTextures();
                }
            }

            // Clean name extraction
            std::string filename = cleanPath.substr(cleanPath.find_last_of('/') + 1);
            size_t lastDot = filename.find_last_of('.');
            if (lastDot != std::string::npos) filename = filename.substr(0, lastDot);

            entity->SetName(filename);
        }
        m_EntityPendingModelLoad = INVALID_ENTITY_ID;
    }

    // 4. THE MULTI-LOAD FIX: Give the model to ALL entities that are waiting for it!
    for (auto& [id, entity] : m_Stage.GetEntities()) {
        if (!entity) continue;

        if (auto* render = entity->GetModule<RenderModule>()) {
            // Standardize the render path before comparing just in case!
            std::string renderCleanPath = render->modelPath;
            std::replace(renderCleanPath.begin(), renderCleanPath.end(), '\\', '/');

            if (renderCleanPath == cleanPath && render->model == nullptr) {
                render->model = loadedModel;
                render->modelPath = cleanPath; // Ensure module uses clean path going forward

                // Build its material instantly so it never spawns invisible!
                if (render->material == nullptr) {
                    render->material = std::make_shared<Material>();
                    render->material->shader = m_MainShader;
                    render->material->data.albedoColor = glm::vec4(1.0f);

                    if (!render->materialPath.empty()) {
                        std::string matCleanPath = render->materialPath;
                        std::replace(matCleanPath.begin(), matCleanPath.end(), '\\', '/');

                        auto matData = MaterialLoader::loadMaterialData(matCleanPath);
                        if (matData.has_value()) {
                            render->material->data = matData.value();
                            render->material->LoadTextures();
                        }
                    }
                }
            }
        }
    }
}

// ==============================================================================
// Input & Shortcuts
// ==============================================================================

void MangoEditor::ProcessToolShortcuts() {
    if (!ImGui::GetIO().WantTextInput && !m_EditorCamera.IsDragging() && !ImGui::IsMouseDown(ImGuiMouseButton_Right)) {
        if (ImGui::IsKeyPressed(ImGuiKey_A)) m_CurrentTool = Tool::Move;
        else if (ImGui::IsKeyPressed(ImGuiKey_S)) m_CurrentTool = Tool::Rotate;
        else if (ImGui::IsKeyPressed(ImGuiKey_D)) m_CurrentTool = Tool::Scale;
    }
}

void MangoEditor::ProcessClipboardShortcuts() {
    if (ImGui::GetIO().WantTextInput) return;

    bool ctrlPressed = ImGui::GetIO().KeyCtrl;
    if (ctrlPressed && ImGui::IsKeyPressed(ImGuiKey_C)) {
        if (!m_SelectedEntities.empty()) m_ClipboardManager.Copy(m_Stage, m_SelectedEntities);
    }
    else if (ctrlPressed && ImGui::IsKeyPressed(ImGuiKey_X)) {
        if (!m_SelectedEntities.empty()) m_ClipboardManager.Cut(m_Stage, m_SelectedEntities);
    }
    else if (ctrlPressed && ImGui::IsKeyPressed(ImGuiKey_V)) {
        if (m_ClipboardManager.HasData()) {
            auto newEntities = m_ClipboardManager.Paste(m_Stage, m_AssetManager, m_EntityPendingModelLoad);
            if (!newEntities.empty()) m_SelectedEntities = newEntities;
        }
    }
}

// ==============================================================================
// UI Rendering Functions
// ==============================================================================

void MangoEditor::DrawLoadingScreen() {
    ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->Pos);
    ImGui::SetNextWindowSize(viewport->Size);
    ImGui::SetNextWindowViewport(viewport->ID);

    ImGuiWindowFlags window_flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse |
        ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNavFocus |
        ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::Begin("LoadingScreen", nullptr, window_flags);
    ImGui::PopStyleVar();

    ImVec2 windowSize = ImGui::GetWindowSize();
    ImVec2 contentSize(400, 150);
    ImGui::SetCursorPos(ImVec2((windowSize.x - contentSize.x) * 0.5f, (windowSize.y - contentSize.y) * 0.5f));
    ImGui::BeginGroup();

    ImGui::PushFont(ImGui::GetIO().FontDefault);
    const char* title = "Mango Engine";
    float titleWidth = ImGui::CalcTextSize(title).x;
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (contentSize.x - titleWidth) * 0.5f);
    ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.22f, 1.0f), "%s", title);
    ImGui::PopFont();
    ImGui::Spacing(); ImGui::Spacing();

    float progress = m_TotalAssetsToLoad > 0 ? (float)m_AssetsLoaded / (float)m_TotalAssetsToLoad : 0.0f;
    ImGui::PushStyleColor(ImGuiCol_PlotHistogram, ImVec4(1.0f, 0.6f, 0.22f, 1.0f));
    ImGui::ProgressBar(progress, ImVec2(contentSize.x, 30), "");
    ImGui::PopStyleColor();
    ImGui::Spacing();

    char loadingText[256];
    snprintf(loadingText, sizeof(loadingText), "Loading assets... %d/%d", m_AssetsLoaded, m_TotalAssetsToLoad);
    float textWidth = ImGui::CalcTextSize(loadingText).x;
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (contentSize.x - textWidth) * 0.5f);
    ImGui::Text("%s", loadingText);

    if (!m_CurrentAssetLoading.empty()) {
        ImGui::Spacing();
        std::string displayPath = m_CurrentAssetLoading;
        if (displayPath.length() > 50) {
            displayPath = "..." + displayPath.substr(displayPath.length() - 47);
        }
        float pathWidth = ImGui::CalcTextSize(displayPath.c_str()).x;
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (contentSize.x - pathWidth) * 0.5f);
        ImGui::TextColored(ImVec4(0.7f, 0.7f, 0.7f, 1.0f), "%s", displayPath.c_str());
    }

    ImGui::EndGroup();
    ImGui::End();
}

void MangoEditor::CreateDockspace() {
    static ImGuiDockNodeFlags dockspace_flags = ImGuiDockNodeFlags_None;
    ImGuiWindowFlags window_flags = ImGuiWindowFlags_MenuBar | ImGuiWindowFlags_NoDocking;

    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    ImGui::SetNextWindowViewport(viewport->ID);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    window_flags |= ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNavFocus;

    if (dockspace_flags & ImGuiDockNodeFlags_PassthruCentralNode)
        window_flags |= ImGuiWindowFlags_NoBackground;

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::Begin("Dockspace Demo", nullptr, window_flags);
    ImGui::PopStyleVar(3);

    ImGuiIO& io = ImGui::GetIO();
    if (io.ConfigFlags & ImGuiConfigFlags_DockingEnable) {
        ImGuiID dockspace_id = ImGui::GetID("MyDockSpace");
        ImGui::DockSpace(dockspace_id, ImVec2(0.0f, 0.0f), dockspace_flags);
    }
    ImGui::End();
}

void MangoEditor::CreateMainMenuBar() {
    // 1. Flag to trigger the save popup. MUST be declared before the menu bar!
    bool openSavePopup = false;

    // 2. The Main Menu Bar
    if (ImGui::BeginMainMenuBar()) {

        if (ImGui::BeginMenu("File")) {
            if (ImGui::MenuItem("New Stage")) {
                m_Stage.Clear();
                m_PhysicsProcess->Clear();
                m_SelectedEntities.clear();
                m_CommandHistory.Clear();
                InitStage();
            }

            ImGui::Separator();

            if (ImGui::BeginMenu("Open Stage")) {
                std::string stagePath = "assets";
                if (std::filesystem::exists(stagePath)) {
                    for (const auto& entry : std::filesystem::directory_iterator(stagePath)) {
                        if (entry.is_regular_file() && entry.path().extension() == ".mango") {
                            std::string stageName = entry.path().stem().string();
                            if (ImGui::MenuItem(stageName.c_str())) {
                                m_Stage.Clear();
                                m_SelectedEntities.clear();
                                m_CommandHistory.Clear();
                                StageSerializer::Load(m_Stage, m_AssetManager, entry.path().string(), m_EntityPendingModelLoad);
                            }
                        }
                    }
                }
                else {
                    ImGui::MenuItem("No stages found.", nullptr, false, false);
                }
                ImGui::EndMenu();
            }

            // Set the flag! Do NOT call ImGui::OpenPopup inside this menu!
            if (ImGui::MenuItem("Save Stage")) {
                openSavePopup = true;
            }

            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("Edit")) {
            ImGui::MenuItem("Undo", "Ctrl+Z");
            ImGui::MenuItem("Redo", "Ctrl+Y");

            ImGui::Separator();

            bool hasSelection = !m_SelectedEntities.empty();
            if (ImGui::MenuItem("Copy", "Ctrl+C", false, hasSelection)) m_ClipboardManager.Copy(m_Stage, m_SelectedEntities);
            if (ImGui::MenuItem("Cut", "Ctrl+X", false, hasSelection)) m_ClipboardManager.Cut(m_Stage, m_SelectedEntities);
            if (ImGui::MenuItem("Paste", "Ctrl+V", false, m_ClipboardManager.HasData())) {
                auto newEntities = m_ClipboardManager.Paste(m_Stage, m_AssetManager, m_EntityPendingModelLoad);
                if (!newEntities.empty()) m_SelectedEntities = newEntities;
            }

            ImGui::Separator();

            if (ImGui::MenuItem("Project Settings")) m_ShowProjectSettings = true;

            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("Entity")) {
            if (ImGui::MenuItem("Create Entity")) m_Stage.CreateEntity();
            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("Tools")) {
            if (ImGui::MenuItem("Move", "A", m_CurrentTool == Tool::Move)) m_CurrentTool = Tool::Move;
            if (ImGui::MenuItem("Rotate", "S", m_CurrentTool == Tool::Rotate)) m_CurrentTool = Tool::Rotate;
            if (ImGui::MenuItem("Scale", "D", m_CurrentTool == Tool::Scale)) m_CurrentTool = Tool::Scale;
            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("Window")) {
            m_PanelManager.DrawPanelMenu();
            ImGui::Separator();
            ImGui::MenuItem("Layouts");
            ImGui::EndMenu();
        }

        // This closes the top bar. ALL popup code must go after this line!
        ImGui::EndMainMenuBar();
    }

    // =========================================================
    // 3. THE POPUP CODE (Safely outside the Menu Bar scope)
    // =========================================================

    // If the flag was tripped by the menu button, tell ImGui to open the popup
    if (openSavePopup) {
        ImGui::OpenPopup("Save Stage");
    }

    // Draw the Modal Popup (Locks the rest of the screen so you don't misclick)
    if (ImGui::BeginPopupModal("Save Stage", NULL, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("Enter Stage Name:");

        static char stageNameBuffer[128] = "New Stage";
        ImGui::InputText("##stagename", stageNameBuffer, IM_ARRAYSIZE(stageNameBuffer));

        ImGui::Separator();

        if (ImGui::Button("Save", ImVec2(120, 0))) {
            std::filesystem::create_directories("assets");
            std::string filepath = "assets/" + std::string(stageNameBuffer) + ".mango";

            StageSerializer::Save(m_Stage, filepath);

            ImGui::CloseCurrentPopup();
        }

        ImGui::SameLine();
        if (ImGui::Button("Cancel", ImVec2(120, 0))) {
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }
}

void MangoEditor::CreateToolbar() {
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 4));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemInnerSpacing, ImVec2(8, 0));

    ImGui::Begin("##Toolbar", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);

    float buttonSize = ImGui::GetWindowHeight() - 8.0f;
    ImGui::SetCursorPosX((ImGui::GetWindowContentRegionMax().x * 0.5f) - (buttonSize * 2.0f));

    // FIX: Branch on STATE, not on button return value
    if (m_currentStageState == StageState::Edit) {
        if (ImGui::Button("PLAY", ImVec2(buttonSize * 2.0f, buttonSize))) {
            m_currentStageState = StageState::Play;

            // 1. BACKUP THE STATE
            StageSerializer::Save(m_Stage, "assets/.temp_play_state.mango");

            // ---> 2. WAKE UP ALL PHYSICS BODIES <---
            m_PhysicsProcess->WakeUpAllBodies();

            // 3. BOOT UP RUNTIME
            m_ScriptProcess->OnRuntimeStart(m_Stage);

            // 4. Auto-Focus Game view
            ImGui::SetWindowFocus("Game");
        }
    }
    else {
        if (ImGui::Button("STOP", ImVec2(buttonSize * 2.0f, buttonSize))) {
            m_currentStageState = StageState::Edit;
            m_ScriptProcess->OnRuntimeStop();
            m_Stage.Clear();
            m_SelectedEntities.clear();
            m_PhysicsProcess->Clear();
            StageSerializer::Load(m_Stage, m_AssetManager, "assets/.temp_play_state.mango", m_EntityPendingModelLoad);
        }
    }

    ImGui::SameLine();

    // Pause / Resume Logic (unchanged)
    if (m_currentStageState == StageState::Play) {
        if (ImGui::Button("PAUSE", ImVec2(buttonSize * 2.0f, buttonSize))) m_currentStageState = StageState::Pause;
    }
    else if (m_currentStageState == StageState::Pause) {
        if (ImGui::Button("RESUME", ImVec2(buttonSize * 2.0f, buttonSize))) m_currentStageState = StageState::Play;
    }

    ImGui::End();
    ImGui::PopStyleVar(2);
}

void MangoEditor::DrawProjectSettingsWindow() {
    if (!m_ShowProjectSettings) return;

    if (ImGui::Begin("Project Settings", &m_ShowProjectSettings)) {

        if (ImGui::CollapsingHeader("Physics", ImGuiTreeNodeFlags_DefaultOpen)) {
            float hertz = 1.0f / m_ProjectSettings.physics.fixedTimeStep;
            if (ImGui::DragFloat("Physics Update Rate (Hz)", &hertz, 1.0f, 20.0f, 240.0f)) {
                m_ProjectSettings.physics.fixedTimeStep = 1.0f / hertz;
            }

            ImGui::DragInt("Max SubSteps", &m_ProjectSettings.physics.maxSubSteps, 1, 1, 10);

            ImGui::DragInt("Collision Steps", &m_ProjectSettings.physics.collisionSteps, 1, 1, 10);

            if (ImGui::DragFloat3("Gravity", &m_ProjectSettings.physics.gravity[0], 0.1f)) {
            }
        }

        if (ImGui::CollapsingHeader("Graphics & Lighting", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::ColorEdit3("Ambient Light", &m_ProjectSettings.graphics.ambientLight[0]);
            ImGui::ColorEdit3("Clear Color", &m_ProjectSettings.graphics.clearColor[0]);
            ImGui::Checkbox("Enable Shadows", &m_ProjectSettings.graphics.enableShadows);
        }

        if (ImGui::CollapsingHeader("Skybox", ImGuiTreeNodeFlags_DefaultOpen)) {
            const char* skyboxTypes[] = { "Procedural Atmospheric", "Custom Cubemap" };
            ImGui::Combo("Skybox Type", &m_ProjectSettings.graphics.skyboxType, skyboxTypes, 2);

            ImGui::Spacing();

            if (m_ProjectSettings.graphics.skyboxType == 0) {
                // PROCEDURAL SETTINGS
                ImGui::Text("Procedural Sun Source:");

                // Create a visible drop zone box
                ImGui::Button(m_ProjectSettings.graphics.sunEntityID == 0 ?
                    " [ Drag & Drop Directional Light Here ] " :
                    (" Sun Assigned: Entity " + std::to_string(m_ProjectSettings.graphics.sunEntityID)).c_str(),
                    ImVec2(-1, 30));

                if (ImGui::BeginDragDropTarget()) {
                    // Assuming your HierarchyPanel sends entities using a payload named "ENTITY"
                    if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("HIERARCHY_ENTITY")) {
                        EntityID droppedID = *(const EntityID*)payload->Data;

                        // Optional: Verify the entity actually has a LightModule before accepting!
                        Entity* droppedEnt = m_Stage.GetEntity(droppedID);
                        if (droppedEnt && droppedEnt->HasModule<LightModule>()) {
                            m_ProjectSettings.graphics.sunEntityID = droppedID;
                        }
                    }
                    ImGui::EndDragDropTarget();
                }

                if (m_ProjectSettings.graphics.sunEntityID != 0) {
                    if (ImGui::Button("Clear Sun")) m_ProjectSettings.graphics.sunEntityID = 0;
                }
            }
            else {
                // CUBEMAP SETTINGS
                ImGui::Text("Cubemap Asset:");
                ImGui::Button(m_ProjectSettings.graphics.cubemapAssetPath.empty() ?
                    " [ Drag & Drop Folder/Asset Here ] " :
                    m_ProjectSettings.graphics.cubemapAssetPath.c_str(),
                    ImVec2(-1, 30));

                // TODO: Add DragDropTarget for "ASSET_BROWSER_ITEM" here later!
            }
        }

        ImGui::Separator();

        if (ImGui::Button("Save Settings")) {
            std::string json;
            glz::write_json(m_ProjectSettings, json);

            // Write the JSON to the disk!
            std::ofstream file("projectsettings.json");
            if (file.is_open()) {
                file << json;
                file.close();
                MANGO_CORE_INFO << "Saved projectsettings.json!" << "\n";
            }
        }
    }
    ImGui::End();
}

void MangoEditor::DrawLightGizmos(Stage& stage, const std::vector<EntityID>& selectedEntities, Mango::DebugRenderer* debugRenderer) {
    if (!debugRenderer) return;

    for (EntityID id : selectedEntities) {
        Entity* entity = stage.GetEntity(id);
        if (!entity) continue;

        auto* transform = entity->GetModule<TransformModule>();
        if (!transform) continue;

        glm::vec3 worldPos(transform->WorldMatrix[3]);
        glm::quat worldRot = glm::normalize(glm::quat_cast(transform->WorldMatrix));

        for (auto* light : entity->GetModules<LightModule>()) {
            // Draw Point Lights
            if (light->type == LightType::Point) {
                debugRenderer->DrawWireSphere(worldPos, light->radius, light->color);
            }
            // Draw Spot Lights
            else if (light->type == LightType::Spot) {
                debugRenderer->DrawSpotlightGizmo(
                    worldPos,
                    worldRot,
                    light->radius,      // How far the light reaches
                    light->cutOff,      // Inner cone
                    light->outerCutOff, // Outer cone
                    light->color        // Color-match the gizmo to the light!
                );
            }
        }
    }
}

void MangoEditor::DrawCameraGizmos(Stage& stage, const std::vector<EntityID>& selectedEntities, Mango::DebugRenderer* debugRenderer) {
    if (!debugRenderer) return;

    // Grab the GameFBO aspect ratio so the gizmo matches the Game Panel perfectly
    float aspect = 16.0f / 9.0f; // Default fallback
    if (m_GameFBO && m_GameFBO->getHeight() > 0) {
        aspect = (float)m_GameFBO->getWidth() / (float)m_GameFBO->getHeight();
    }

    for (EntityID id : selectedEntities) {
        Entity* entity = stage.GetEntity(id);
        if (!entity) continue;

        auto* transform = entity->GetModule<TransformModule>();
        if (!transform) continue;

        glm::vec3 worldPos(transform->WorldMatrix[3]);
        glm::quat worldRot = glm::normalize(glm::quat_cast(transform->WorldMatrix));

        for (auto* camera : entity->GetModules<CameraModule>()) {
            // Draw a bright white/gray camera frustum
            debugRenderer->DrawFrustumGizmo(
                worldPos,
                worldRot,
                camera->fov,
                aspect,
                camera->nearPlane,
                camera->farPlane,
                glm::vec3(0.8f, 0.8f, 0.8f)
            );
        }
    }
}

void MangoEditor::ProcessUndoRedoShortcuts() {
    // Only trigger if we aren't typing in a text box
    if (ImGui::GetIO().WantTextInput) return;

    bool ctrlPressed = ImGui::IsKeyDown(ImGuiKey_LeftCtrl) || ImGui::IsKeyDown(ImGuiKey_RightCtrl);
    bool shiftPressed = ImGui::IsKeyDown(ImGuiKey_LeftShift) || ImGui::IsKeyDown(ImGuiKey_RightShift);

    if (ctrlPressed && ImGui::IsKeyPressed(ImGuiKey_Z, false)) {
        if (shiftPressed) {
            m_CommandHistory.Redo(); // Ctrl+Shift+Z
        }
        else {
            m_CommandHistory.Undo(); // Ctrl+Z
        }
    }

    if (ctrlPressed && ImGui::IsKeyPressed(ImGuiKey_Y, false)) {
        m_CommandHistory.Redo(); // Ctrl+Y
    }
}

void MangoEditor::ProcessSelectionShortcuts() {
    // Don't trigger if the user is typing in a text box
    if (ImGui::GetIO().WantTextInput) return;

    bool ctrlPressed = ImGui::IsKeyDown(ImGuiKey_LeftCtrl) || ImGui::IsKeyDown(ImGuiKey_RightCtrl);
    bool shiftPressed = ImGui::IsKeyDown(ImGuiKey_LeftShift) || ImGui::IsKeyDown(ImGuiKey_RightShift);

    // If Ctrl + A is pressed
    if (ctrlPressed && ImGui::IsKeyPressed(ImGuiKey_A, false)) {

        if (shiftPressed) {
            // Ctrl + Shift + A -> DESELECT ALL
            m_SelectedEntities.clear();
        }
        else {
            // Ctrl + A -> SELECT ALL
            m_SelectedEntities.clear();

            // Loop through the whole stage and grab every valid ID
            for (const auto& [id, entity] : m_Stage.GetEntities()) {
                if (entity) {
                    m_SelectedEntities.push_back(id);
                }
            }
        }
    }
}

void MangoEditor::OnSceneLoad(const SceneLoadEvent& event) {
    MANGO_CORE_INFO << "Opening Scene: " << event.filepath << "\n";
    m_CurrentPrefabEditingPath = ""; // We are in a scene now, not a prefab!

    m_Stage.Clear();
    m_SelectedEntities.clear();
    m_CommandHistory.Clear();
    StageSerializer::Load(m_Stage, m_AssetManager, event.filepath, m_EntityPendingModelLoad);
}

void MangoEditor::OnPrefabEdit(const PrefabEditEvent& event) {
    MANGO_CORE_INFO << "Entering Prefab Isolation Mode: " << event.filepath << "\n";
    m_CurrentPrefabEditingPath = event.filepath; // Track that we are editing a prefab

    m_Stage.Clear();
    m_SelectedEntities.clear();
    m_CommandHistory.Clear();

    // Spawn a default light so we can see the prefab
    InitStage();

    // Load the prefab as the only object in the stage!
    PrefabSerializer::Load(m_Stage, m_AssetManager, event.filepath, m_EntityPendingModelLoad);
}

void MangoEditor::OnAssetSelected(const AssetSelectedEvent& event) {
    m_SelectedAssetPath = event.filepath;
    m_SelectedEntities.clear(); // Instantly switch UI focus from Entity to Asset!
}

#include <filesystem>
#include <fstream>
#include "Core/Engine/Logger.h"

// Include Windows API so we can explicitly hide the folder
#ifdef _WIN32
#include <windows.h>
#endif

namespace fs = std::filesystem;

void MangoEditor::GenerateVSCodeWorkspace() {
    fs::path vscodeDir = "assets/.vscode";
    fs::path settingsFile = vscodeDir / "settings.json";

    if (!fs::exists(vscodeDir)) {
        fs::create_directories(vscodeDir);

#ifdef _WIN32
        // Explicitly tell Windows to hide the .vscode folder
        SetFileAttributesA(vscodeDir.string().c_str(), FILE_ATTRIBUTE_HIDDEN);
#endif
    }

    // Always overwrite/generate to ensure settings are up-to-date
    std::ofstream out(settingsFile);
    if (out.is_open()) {
        out << "{\n";

        // FIX: Point up one directory level because VS Code's root is now 'assets'
        out << "    \"Lua.workspace.library\": [\n";
        out << "        \"../Core/LuaAPI\"\n";
        out << "    ],\n";

        // Disable the annoying lowercase-global warning
        out << "    \"Lua.diagnostics.disable\": [\n";
        out << "        \"lowercase-global\"\n";
        out << "    ]\n";

        out << "}\n";
        out.close();
        MANGO_CORE_INFO << "Generated VS Code workspace settings in assets/.vscode";
    }
}