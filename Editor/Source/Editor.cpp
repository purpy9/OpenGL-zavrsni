#include <glad/glad.h>
#include <glfw3.h>

#define GLM_ENABLE_EXPERIMENTAL
#include <glm.hpp>
#include <gtc/matrix_transform.hpp>
#include <gtc/quaternion.hpp>
#include <gtc/type_ptr.hpp>
#include <gtx/matrix_decompose.hpp>

#include <iostream>
#include <memory>
#include <string>
#include <algorithm>
#include <unordered_map>
#include <filesystem>
#include <fstream>
namespace fs = std::filesystem;

#include "imgui.h"
#include "imgui_internal.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include "ImGuizmo.h"
#include "stb_image.h"

#include "Core/Shader.h"
#include "Core/Model.h"
#include "Core/FileDialog.h"
#include "Core/Framebuffer.h"
#include "Core/Camera.h"
#include "Core/GridRenderer.h"
#include "Core/Stage.h"
#include "Core/RenderModule.h"
#include "Core/LightModule.h"
#include "Core/Material.h"
#include "Core/TransformProcess.h"
#include "Core/RenderProcess.h"
#include "Core/EventBus.h"
#include "Core/AssetManager.h"
#include "Core/ModelLoader.h"
#include "Core/ImageLoader.h"

// Panel includes
#include "Core/Panel.h"
#include "Core/PanelManager.h"
#include "Core/HierarchyPanel.h"
#include "Core/PropertiesPanel.h"
#include "Core/ViewportPanel.h"
#include "Core/AssetBrowserPanel.h"
#include "Core/MaterialLoader.h"
#include "Core/ClipboardManager.h"

//global variables
static GLFWwindow* window = nullptr;
static EventBus eventBus;
static AssetManager assetManager(eventBus);
static PanelManager panelManager;
static ClipboardManager clipboardManager;

static bool assetsPreloaded = false;
static bool isLoadingAssets = false;
static int totalAssetsToLoad = 0;
static int assetsLoaded = 0;
static std::string currentAssetLoading = "";

struct AssetLoadingState {
    std::vector<std::string> assetsToLoad;
    size_t currentIndex = 0;
    bool isComplete = false;
    int assetsPerFrame = 1;
};
static AssetLoadingState loadingState;


static int screenWidth = 1280;
static int screenHeight = 720;
Camera camera(glm::vec3(0.0f, 0.0f, 15.0f));

Tool currentTool = Tool::Move;
std::vector<EntityID> selectedEntities;
EntityID entityPendingModelLoad = INVALID_ENTITY_ID;

bool showGrid = true;
float gridThickness = 1.0f;

std::unordered_map<std::string, std::shared_ptr<Model>> modelCache;
Stage stage;

static void setMangoDarkTheme();
static void initializeDefaultScene(Stage& stage);

static void onModelLoaded(const AssetLoadedEvent<ModelAsset>& event) {
    std::cout << "EVENT: Model data received for: " << event.asset->path << std::endl;

    if (modelCache.find(event.asset->path) == modelCache.end()) {
        auto renderableModel = std::make_shared<Model>(event.asset);
        modelCache[event.asset->path] = renderableModel;
    }

    if (entityPendingModelLoad != INVALID_ENTITY_ID) {
        Entity* entity = stage.GetEntity(entityPendingModelLoad);
        if (entity && entity->HasModule<RenderModule>()) {
            entity->GetModule<RenderModule>()->model = modelCache[event.asset->path];

            std::string path = event.asset->path;
            size_t lastSlash = path.find_last_of("/\\");
            size_t lastDot = path.find_last_of('.');

            std::string filename;
            if (lastSlash != std::string::npos) {
                filename = path.substr(lastSlash + 1);
            }
            else {
                filename = path;
            }

            if (lastDot != std::string::npos && lastDot > lastSlash) {
                filename = filename.substr(0, lastDot - (lastSlash + 1));
            }

            entity->SetName(filename);
        }
        entityPendingModelLoad = INVALID_ENTITY_ID;
    }
}

static void collectAssetsRecursive(const std::string& directory, std::vector<std::string>& outPaths) {
    try {
        for (const auto& entry : fs::recursive_directory_iterator(directory)) {
            if (fs::is_regular_file(entry)) {
                std::string path = entry.path().string();
                std::string ext = path.substr(path.find_last_of('.') + 1);
                std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);

                bool isModel = (ext == "gltf" || ext == "glb" || ext == "obj" || ext == "fbx");
                bool isTexture = (ext == "png" || ext == "jpg" || ext == "jpeg" || ext == "bmp" || ext == "tga");
                bool isSound = (ext == "wav" || ext == "mp3" || ext == "ogg");

                if (isModel || isTexture || isSound) {
                    outPaths.push_back(path);
                }
            }
        }
    }
    catch (const fs::filesystem_error& e) {
        std::cerr << "Error collecting assets: " << e.what() << std::endl;
    }
}

static bool loadAssetsIncremental() {
    if (loadingState.currentIndex >= loadingState.assetsToLoad.size()) {
        loadingState.isComplete = true;
        return true;
    }

    int assetsLoadedThisFrame = 0;
    while (loadingState.currentIndex < loadingState.assetsToLoad.size() &&
        assetsLoadedThisFrame < loadingState.assetsPerFrame) {

        const std::string& path = loadingState.assetsToLoad[loadingState.currentIndex];
        currentAssetLoading = path;

        std::cout << "Preloading asset [" << (loadingState.currentIndex + 1) << "/"
            << loadingState.assetsToLoad.size() << "]: " << path << std::endl;

        assetManager.loadAsset(path);

        loadingState.currentIndex++;
        assetsLoadedThisFrame++;
        assetsLoaded = loadingState.currentIndex;
    }

    return false;
}

static void drawLoadingScreen() {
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

    // Center content
    ImVec2 windowSize = ImGui::GetWindowSize();
    ImVec2 contentSize(400, 150);
    ImVec2 contentPos((windowSize.x - contentSize.x) * 0.5f, (windowSize.y - contentSize.y) * 0.5f);

    ImGui::SetCursorPos(contentPos);
    ImGui::BeginGroup();

    // Title
    ImGui::PushFont(ImGui::GetIO().FontDefault);
    const char* title = "Mango Engine";
    float titleWidth = ImGui::CalcTextSize(title).x;
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (contentSize.x - titleWidth) * 0.5f);
    ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.22f, 1.0f), "%s", title);
    ImGui::PopFont();

    ImGui::Spacing();
    ImGui::Spacing();

    // Progress bar
    float progress = totalAssetsToLoad > 0 ? (float)assetsLoaded / (float)totalAssetsToLoad : 0.0f;
    ImGui::PushStyleColor(ImGuiCol_PlotHistogram, ImVec4(1.0f, 0.6f, 0.22f, 1.0f));
    ImGui::ProgressBar(progress, ImVec2(contentSize.x, 30), "");
    ImGui::PopStyleColor();

    ImGui::Spacing();

    // Loading text
    char loadingText[256];
    snprintf(loadingText, sizeof(loadingText), "Loading assets... %d/%d", assetsLoaded, totalAssetsToLoad);
    float textWidth = ImGui::CalcTextSize(loadingText).x;
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (contentSize.x - textWidth) * 0.5f);
    ImGui::Text("%s", loadingText);

    // Current asset being loaded (truncate if too long)
    if (!currentAssetLoading.empty()) {
        ImGui::Spacing();
        std::string displayPath = currentAssetLoading;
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

static void initializeAssetSystem() {
    std::cout << "--- Registering Asset Loaders ---" << std::endl;
    assetManager.registerLoader(std::make_unique<GltfLoader>());
    assetManager.registerLoader(std::make_unique<ObjLoader>());
    assetManager.registerLoader(std::make_unique<FbxLoader>());
    assetManager.registerLoader(std::make_unique<ImageLoader>());
    assetManager.registerLoader(std::make_unique<MaterialLoader>());
    std::cout << "--- Registration Complete ---" << std::endl;

    eventBus.Subscribe<AssetLoadedEvent<ModelAsset>>(nullptr, onModelLoaded);
}

static void framebuffer_size_callback(GLFWwindow* window, int width, int height) {
    glViewport(0, 0, width, height);
}

static void scroll_callback(GLFWwindow* window, double xoffset, double yoffset) {
    Camera* camera = static_cast<Camera*>(glfwGetWindowUserPointer(window));
    if (camera) {
        bool altPressed = (glfwGetKey(window, GLFW_KEY_LEFT_ALT) == GLFW_PRESS ||
            glfwGetKey(window, GLFW_KEY_RIGHT_ALT) == GLFW_PRESS);
        camera->ProcessMouseScroll(yoffset, altPressed);
    }
}

static void setWindowIcon(const std::string& filename) {
    GLFWimage images[1];
    int channels = 0;

    images[0].pixels = stbi_load(filename.c_str(), &images[0].width, &images[0].height, &channels, 4);

    if (!images[0].pixels) {
        std::cerr << "Failed to load window icon: " << filename << std::endl;
    }

    glfwSetWindowIcon(window, 1, images);

    stbi_image_free(images[0].pixels);
}

static GLFWwindow* initializeGLFWWindow() {
    if (!glfwInit()) {
        std::cout << "Failed to initialize GLFW" << std::endl;
        return nullptr;
    }

    glfwWindowHint(GLFW_SAMPLES, 8);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    window = glfwCreateWindow(screenWidth, screenHeight, "Mango Engine - ver1.0", NULL, NULL);
    if (!window) {
        std::cout << "Failed to create GLFW window" << std::endl;
        glfwTerminate();
        return nullptr;
    }

    glfwMakeContextCurrent(window);
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    glfwSetScrollCallback(window, scroll_callback); 
    setWindowIcon("resources/icons/my_icon.png");

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::cout << "Failed to initialize GLAD" << std::endl;
        return nullptr;
    }

    // OpenGL settings
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    return window;
}

static void initializeImGui() {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO(); (void)io;

    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;

    ImGuiStyle& style = ImGui::GetStyle();
    if (io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable) {
        style.WindowRounding = 0.0f;
        style.Colors[ImGuiCol_WindowBg].w = 1.0f;
    }

    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 330");
    setMangoDarkTheme();
}

static void createDockspace() {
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
    ImGui::PopStyleVar();
    ImGui::PopStyleVar(2);

    ImGuiIO& io = ImGui::GetIO();
    if (io.ConfigFlags & ImGuiConfigFlags_DockingEnable) {
        ImGuiID dockspace_id = ImGui::GetID("MyDockSpace");
        ImGui::DockSpace(dockspace_id, ImVec2(0.0f, 0.0f), dockspace_flags);
    }

    ImGui::End();
}

static void setMangoDarkTheme() {
    ImGuiIO& io = ImGui::GetIO();

    ImFont* font = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeui.ttf", 18.0f);
    if (font) {
        io.FontDefault = font;
    }
    else {
        io.Fonts->AddFontDefault();
    }

    ImGuiStyle* style = &ImGui::GetStyle();

    ImVec4 accent = ImVec4(1.00f, 0.60f, 0.22f, 1.00f);
    ImVec4 accent_hover = ImVec4(1.00f, 0.68f, 0.35f, 1.00f);
    ImVec4 accent_active = ImVec4(1.00f, 0.55f, 0.15f, 1.00f);

    ImVec4 bg_main = ImVec4(0.13f, 0.13f, 0.13f, 1.00f);
    ImVec4 bg_window = ImVec4(0.16f, 0.16f, 0.16f, 1.00f);
    ImVec4 bg_element = ImVec4(0.25f, 0.25f, 0.25f, 1.00f);

    ImVec4 text = ImVec4(0.95f, 0.95f, 0.95f, 1.00f);
    ImVec4 border = ImVec4(0.30f, 0.30f, 0.30f, 1.00f);

    style->WindowRounding = 4.0f;
    style->ChildRounding = 4.0f;
    style->FrameRounding = 3.0f;
    style->PopupRounding = 4.0f;
    style->ScrollbarRounding = 9.0f;
    style->GrabRounding = 3.0f;
    style->TabRounding = 4.0f;

    style->WindowBorderSize = 1.0f;
    style->FrameBorderSize = 0.0f;
    style->PopupBorderSize = 1.0f;

    style->WindowPadding = ImVec2(10.0f, 10.0f);
    style->FramePadding = ImVec2(8.0f, 5.0f);
    style->ItemSpacing = ImVec2(8.0f, 6.0f);
    style->ItemInnerSpacing = ImVec2(6.0f, 6.0f);
    style->ScrollbarSize = 15.0f;

    ImVec4* colors = style->Colors;
    colors[ImGuiCol_Text] = text;
    colors[ImGuiCol_TextDisabled] = ImVec4(0.50f, 0.50f, 0.50f, 1.00f);
    colors[ImGuiCol_WindowBg] = bg_window;
    colors[ImGuiCol_ChildBg] = bg_window;
    colors[ImGuiCol_PopupBg] = bg_main;
    colors[ImGuiCol_Border] = border;
    colors[ImGuiCol_BorderShadow] = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);
    colors[ImGuiCol_FrameBg] = bg_element;
    colors[ImGuiCol_FrameBgHovered] = ImVec4(0.35f, 0.35f, 0.35f, 1.00f);
    colors[ImGuiCol_FrameBgActive] = ImVec4(0.20f, 0.20f, 0.20f, 1.00f);
    colors[ImGuiCol_TitleBg] = bg_main;
    colors[ImGuiCol_TitleBgActive] = bg_main;
    colors[ImGuiCol_TitleBgCollapsed] = bg_main;
    colors[ImGuiCol_MenuBarBg] = bg_main;
    colors[ImGuiCol_ScrollbarBg] = bg_main;
    colors[ImGuiCol_ScrollbarGrab] = bg_element;
    colors[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.35f, 0.35f, 0.35f, 1.00f);
    colors[ImGuiCol_ScrollbarGrabActive] = accent_active;
    colors[ImGuiCol_CheckMark] = accent;
    colors[ImGuiCol_SliderGrab] = ImVec4(0.60f, 0.60f, 0.60f, 1.00f);
    colors[ImGuiCol_SliderGrabActive] = accent;
    colors[ImGuiCol_Button] = bg_element;
    colors[ImGuiCol_ButtonHovered] = ImVec4(0.35f, 0.35f, 0.35f, 1.00f);
    colors[ImGuiCol_ButtonActive] = accent_active;
    colors[ImGuiCol_Header] = bg_element;
    colors[ImGuiCol_HeaderHovered] = accent_hover;
    colors[ImGuiCol_HeaderActive] = accent_active;
    colors[ImGuiCol_Separator] = border;
    colors[ImGuiCol_SeparatorHovered] = accent_hover;
    colors[ImGuiCol_SeparatorActive] = accent_active;
    colors[ImGuiCol_ResizeGrip] = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);
    colors[ImGuiCol_ResizeGripHovered] = accent_hover;
    colors[ImGuiCol_ResizeGripActive] = accent_active;
    colors[ImGuiCol_Tab] = bg_element;
    colors[ImGuiCol_TabHovered] = accent_hover;
    colors[ImGuiCol_TabActive] = accent;
    colors[ImGuiCol_TabUnfocused] = bg_main;
    colors[ImGuiCol_TabUnfocusedActive] = bg_window;
    colors[ImGuiCol_DockingPreview] = accent;
    colors[ImGuiCol_DockingEmptyBg] = bg_main;
    colors[ImGuiCol_PlotLines] = accent;
    colors[ImGuiCol_PlotLinesHovered] = accent_hover;
    colors[ImGuiCol_PlotHistogram] = accent;
    colors[ImGuiCol_PlotHistogramHovered] = accent_hover;
    colors[ImGuiCol_TextSelectedBg] = accent;
    colors[ImGuiCol_DragDropTarget] = accent_hover;
    colors[ImGuiCol_NavHighlight] = accent_hover;
    colors[ImGuiCol_NavWindowingHighlight] = accent;
    colors[ImGuiCol_NavWindowingDimBg] = ImVec4(0.80f, 0.80f, 0.80f, 0.20f);
    colors[ImGuiCol_ModalWindowDimBg] = ImVec4(0.20f, 0.20f, 0.20f, 0.35f);
}

static void createMainMenuBar(Stage& stage, 
                             std::unordered_map<std::string, std::shared_ptr<Model>>& modelCache,
                             std::shared_ptr<Shader> mainShader) {
    if (ImGui::BeginMainMenuBar()) {
        if (ImGui::BeginMenu("File")) {
            if (ImGui::MenuItem("New")) {}
            if (ImGui::MenuItem("Open")) {}
            if (ImGui::MenuItem("Save")) {}
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Edit")) {
            if (ImGui::MenuItem("Undo", "Ctrl+Z")) {}
            if (ImGui::MenuItem("Redo", "Ctrl+Y")) {}
            ImGui::Separator();
            
            bool hasSelection = !selectedEntities.empty();
            if (ImGui::MenuItem("Copy", "Ctrl+C", false, hasSelection)) {
                clipboardManager.Copy(stage, selectedEntities);
            }
            if (ImGui::MenuItem("Cut", "Ctrl+X", false, hasSelection)) {
                clipboardManager.Cut(stage, selectedEntities);
            }
            if (ImGui::MenuItem("Paste", "Ctrl+V", false, clipboardManager.HasData())) {
                auto newEntities = clipboardManager.Paste(stage, modelCache, mainShader);
                if (!newEntities.empty()) {
                    selectedEntities = newEntities;
                }
            }
            
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Entity")) {
            if (ImGui::MenuItem("Create Entity")) {
                stage.CreateEntity();
            }
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Tools")) {
            if (ImGui::MenuItem("Move", "A", currentTool == Tool::Move)) {
                currentTool = Tool::Move;
            }
            if (ImGui::MenuItem("Rotate", "S", currentTool == Tool::Rotate)) {
                currentTool = Tool::Rotate;
            }
            if (ImGui::MenuItem("Scale", "D", currentTool == Tool::Scale)) {
                currentTool = Tool::Scale;
            }
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Window")) {
            if (ImGui::MenuItem("Asset Browser")) {}
            if (ImGui::MenuItem("Layouts")) {}
            ImGui::EndMenu();
        }
        ImGui::EndMainMenuBar();
    }
}

static void renderImGuiFrame() {
    int displayW, displayH;
    glfwGetFramebufferSize(window, &displayW, &displayH);
    glViewport(0, 0, displayW, displayH);
    glClearColor(24.0f / 255.0f, 24.0f / 255.0f, 24.0f / 255.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

    if (ImGui::GetIO().ConfigFlags & ImGuiConfigFlags_ViewportsEnable) {
        GLFWwindow* backup_current_context = glfwGetCurrentContext();
        ImGui::UpdatePlatformWindows();
        ImGui::RenderPlatformWindowsDefault();
        glfwMakeContextCurrent(backup_current_context);
    }
}

static void processToolShortcuts() {
    if (!ImGui::GetIO().WantTextInput && !camera.IsDragging() && !ImGui::IsMouseDown(ImGuiMouseButton_Right)) {
        if (ImGui::IsKeyPressed(ImGuiKey_A)) {
            currentTool = Tool::Move;
        }
        else if (ImGui::IsKeyPressed(ImGuiKey_S)) {
            currentTool = Tool::Rotate;
        }
        else if (ImGui::IsKeyPressed(ImGuiKey_D)) {
            currentTool = Tool::Scale;
        }
    }
}

static void processClipboardShortcuts(std::unordered_map<std::string, std::shared_ptr<Model>>& modelCache,
                                     std::shared_ptr<Shader> mainShader) {
    if (ImGui::GetIO().WantTextInput) return;
    
    bool ctrlPressed = ImGui::GetIO().KeyCtrl;
    
    if (ctrlPressed && ImGui::IsKeyPressed(ImGuiKey_C)) {
        if (!selectedEntities.empty()) {
            clipboardManager.Copy(stage, selectedEntities);
        }
    }
    else if (ctrlPressed && ImGui::IsKeyPressed(ImGuiKey_X)) {
        if (!selectedEntities.empty()) {
            clipboardManager.Cut(stage, selectedEntities);
        }
    }
    else if (ctrlPressed && ImGui::IsKeyPressed(ImGuiKey_V)) {
        if (clipboardManager.HasData()) {
            auto newEntities = clipboardManager.Paste(stage, modelCache, mainShader);
            if (!newEntities.empty()) {
                selectedEntities = newEntities;
            }
        }
    }
}

static void newUiFrame() {
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();
    ImGuizmo::BeginFrame();
}

static void imGuiTerminate() {
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
}

static float deltaTimeCalculation(float& lastFrame) {
    float currentFrame = glfwGetTime();
    float deltaTime = currentFrame - lastFrame;
    lastFrame = currentFrame;
    return deltaTime;
}

static void initializeDefaultScene(Stage& stage) {
    Entity* defaultLight = stage.CreateEntity("Default Light");

    auto& lightModule = defaultLight->AddModule<LightModule>();
    lightModule.type = LightType::Point;
    lightModule.color = glm::vec3(1.0f, 1.0f, 1.0f);
    lightModule.intensity = 1.0f;
    lightModule.constant = 1.0f;
    lightModule.linear = 0.09f;
    lightModule.quadratic = 0.032f;
    lightModule.enabled = true;

    auto* lightTransform = defaultLight->GetModule<TransformModule>();
    lightTransform->Position = glm::vec3(0.0f, 0.0f, 0.0f);
}

int main() {
    initializeAssetSystem();

    window = initializeGLFWWindow();
    if (!window) return -1;

    initializeImGui();
    glfwSetWindowUserPointer(window, &camera);

    // Collect assets to load
    if (!assetsPreloaded) {
        isLoadingAssets = true;
        std::cout << "--- Collecting Assets ---" << std::endl;
        collectAssetsRecursive("assets", loadingState.assetsToLoad);
        totalAssetsToLoad = loadingState.assetsToLoad.size();
        assetsLoaded = 0;
        std::cout << "--- Found " << totalAssetsToLoad << " assets to load ---" << std::endl;
    }

    // Core systems
    TransformProcess transformProcess;
    RenderProcess renderProcess;
    auto mainShader = std::make_shared<Shader>("resources/shaders/lit_vert.glsl",
                                               "resources/shaders/lit_frag.glsl");
    auto outlineShader = std::make_shared<Shader>("resources/shaders/outline_vert.glsl",
                                                  "resources/shaders/outline_frag.glsl");
    auto pickingShader = std::make_shared<Shader>("resources/shaders/picking_vert.glsl",
                                                  "resources/shaders/picking_frag.glsl");
    GridRenderer gridRenderer;
    Framebuffer viewportFBO(screenWidth, screenHeight);

    float lastFrame = 0.0f;

    // Main loop
    while (!glfwWindowShouldClose(window)) {
        float deltaTime = deltaTimeCalculation(lastFrame);

        glfwPollEvents();

        // Begin UI frame
        newUiFrame();

        // Handle loading phase
        if (isLoadingAssets) {
            // Clear background
            glClearColor(0.13f, 0.13f, 0.13f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

            // Draw loading screen
            drawLoadingScreen();

            // Load assets incrementally
            if (loadAssetsIncremental()) {
                std::cout << "--- Asset Preload Complete ---" << std::endl;
                assetsPreloaded = true;
                isLoadingAssets = false;

                // Now create and register panels
                panelManager.RegisterPanel("hierarchy",
                    std::make_unique<HierarchyPanel>(stage, selectedEntities));
                panelManager.RegisterPanel("properties",
                    std::make_unique<PropertiesPanel>(stage, selectedEntities, mainShader, assetManager, entityPendingModelLoad));
                panelManager.RegisterPanel("viewport",
                    std::make_unique<ViewportPanel>(stage, viewportFBO, renderProcess, gridRenderer, camera,
                        mainShader, outlineShader, pickingShader, assetManager, selectedEntities, entityPendingModelLoad,
                        currentTool, showGrid, gridThickness));
                panelManager.RegisterPanel("assetBrowser",
                    std::make_unique<AssetBrowserPanel>(assetManager, eventBus));

                initializeDefaultScene(stage);
            }
        }
        else {
            // Normal editor operation
            transformProcess.Update(stage, deltaTime);

            bool canCameraUpdate = !ImGuizmo::IsUsing() && !ImGuizmo::IsOver();
            camera.UpdateInput(glfwGetCurrentContext(), deltaTime, canCameraUpdate);

            processToolShortcuts();
            processClipboardShortcuts(modelCache, mainShader);

            createDockspace();
            createMainMenuBar(stage, modelCache, mainShader);
            panelManager.DrawAllPanels();
        }

        // Render UI
        ImGui::Render();
        renderImGuiFrame();

        glfwSwapBuffers(window);
    }

    // Cleanup
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
    imGuiTerminate();
    glfwTerminate();
    return 0;
}