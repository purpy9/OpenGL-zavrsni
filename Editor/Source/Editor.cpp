#include <glad/glad.h>                  //loader for modern OpenGL function pointers
#include <glfw3.h>                      //library for creating windows, contexts, and handling user input

#define GLM_ENABLE_EXPERIMENTAL
#include <glm.hpp>                      //library for matrix math
#include <gtc/matrix_transform.hpp>     //library for matrix transformation
#include <gtc/quaternion.hpp>

#include <iostream>                     //library for input/output to console
#include <memory>

#include "imgui.h"                      //core imgui library
#include "imgui_internal.h"
#include "imgui_impl_glfw.h"            //imgui implementation for glfw
#include "imgui_impl_opengl3.h"         //imgui implementation for opengl3

#include "core/Shader.h"                //Shader header file
#include "core/Model.h"                 //Model header file
#include "core/FileDialog.h"            //File dialog header file
#include "core/Framebuffer.h"           //Framebuffer header file
#include "core/Camera.h"
#include "core/GridRenderer.h"
#include "core/Stage.h"
#include "core/RenderModule.h"
#include "core/Material.h"
#include "core/TransformProcess.h"
#include "core/RenderProcess.h"

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>                  //Header file for loading images - temp

// --- global variables ---
int screenWidth = 1280;
int screenHeight = 720;
Camera camera(glm::vec3(0.0f, 0.0f, 15.0f));

//function to handle window resizing
static void framebuffer_size_callback(GLFWwindow* window, int width, int height) {
    glViewport(0, 0, width, height);
}

//function for loading a file and setting it as an icon
static void setWindwowIcon(GLFWwindow* window, const char* filename) {
    GLFWimage images[1];
    int channels;
    images[0].pixels = stbi_load(filename, &images[0].width, &images[0].height, &channels, 4);
    if (!images[0].pixels) {
        std::cerr << "Failed to load icon: " << filename << std::endl;
        return;
    }

    glfwSetWindowIcon(window, 1, images);
    stbi_image_free(images[0].pixels);
}

//function for initializing glfwwindow
static GLFWwindow* initializeGLFWWindow() {
    //Initializing GLFW
    if (!glfwInit()) {
        std::cout << "Failed to initialize GLFW" << std::endl;
        return nullptr;
    }
    glfwWindowHint(GLFW_SAMPLES, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    // Creating a window
    GLFWwindow* window = glfwCreateWindow(screenWidth, screenHeight, "Mango Engine - ver1.0", NULL, NULL);
    if (!window) {
        std::cout << "Failed to create GLFW window" << std::endl;
        glfwTerminate();
        return nullptr;
    }
    glfwMakeContextCurrent(window);
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    setWindwowIcon(window, "resources/icons/my_icon.png");

    //Loading GLAD
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::cout << "Failed to initialize GLAD" << std::endl;
        return nullptr;
    }

    return window;
}

//static void setWindowsTheme() {
//    ImGuiIO& io = ImGui::GetIO();
//    io.Fonts->Clear();
//
//    ImFontConfig fontConfig;
//    fontConfig.GlyphOffset.y = -1.0f;
//
//    ImFont* font = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeui.ttf", 18.0f, &fontConfig);
//
//    if (font != NULL) {
//        io.FontDefault = font;
//    }
//
//    ImGuiStyle* style = &ImGui::GetStyle();
//    int hspacing = 8;
//    int vspacing = 6;
//    style->DisplaySafeAreaPadding = ImVec2(0, 0);
//    style->WindowPadding = ImVec2(hspacing / 2, vspacing);
//    style->FramePadding = ImVec2(hspacing, vspacing);
//    style->ItemSpacing = ImVec2(hspacing, vspacing);
//    style->ItemInnerSpacing = ImVec2(hspacing, vspacing);
//    style->IndentSpacing = 20.0f;
//
//    style->WindowRounding = 0.0f;
//    style->FrameRounding = 0.0f;
//
//    style->WindowBorderSize = 0.0f;
//    style->FrameBorderSize = 1.0f;
//    style->PopupBorderSize = 1.0f;
//
//    style->ScrollbarSize = 20.0f;
//    style->ScrollbarRounding = 0.0f;
//    style->GrabMinSize = 5.0f;
//    style->GrabRounding = 0.0f;
//
//    ImVec4 white = ImVec4(1.00f, 1.00f, 1.00f, 1.00f);
//    ImVec4 transparent = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);
//    ImVec4 dark = ImVec4(0.00f, 0.00f, 0.00f, 0.20f);
//    ImVec4 darker = ImVec4(0.00f, 0.00f, 0.00f, 0.50f);
//
//    ImVec4 background = ImVec4(0.95f, 0.95f, 0.95f, 1.00f);
//    ImVec4 text = ImVec4(0.10f, 0.10f, 0.10f, 1.00f);
//    ImVec4 border = ImVec4(0.60f, 0.60f, 0.60f, 1.00f);
//    ImVec4 grab = ImVec4(0.69f, 0.69f, 0.69f, 1.00f);
//    ImVec4 header = ImVec4(0.86f, 0.86f, 0.86f, 1.00f);
//    ImVec4 active = ImVec4(0.00f, 0.47f, 0.84f, 1.00f);
//    ImVec4 hover = ImVec4(0.00f, 0.47f, 0.84f, 0.20f);
//
//    style->Colors[ImGuiCol_Text] = text;
//    style->Colors[ImGuiCol_WindowBg] = background;
//    style->Colors[ImGuiCol_ChildBg] = background;
//    style->Colors[ImGuiCol_PopupBg] = white;
//
//    style->Colors[ImGuiCol_Border] = border;
//    style->Colors[ImGuiCol_BorderShadow] = transparent;
//
//    style->Colors[ImGuiCol_Button] = header;
//    style->Colors[ImGuiCol_ButtonHovered] = hover;
//    style->Colors[ImGuiCol_ButtonActive] = active;
//
//    style->Colors[ImGuiCol_FrameBg] = white;
//    style->Colors[ImGuiCol_FrameBgHovered] = hover;
//    style->Colors[ImGuiCol_FrameBgActive] = active;
//
//    style->Colors[ImGuiCol_MenuBarBg] = header;
//    style->Colors[ImGuiCol_Header] = header;
//    style->Colors[ImGuiCol_HeaderHovered] = hover;
//    style->Colors[ImGuiCol_HeaderActive] = active;
//
//    style->Colors[ImGuiCol_CheckMark] = text;
//    style->Colors[ImGuiCol_SliderGrab] = grab;
//    style->Colors[ImGuiCol_SliderGrabActive] = darker;
//
//    style->Colors[ImGuiCol_ScrollbarBg] = header;
//    style->Colors[ImGuiCol_ScrollbarGrab] = grab;
//    style->Colors[ImGuiCol_ScrollbarGrabHovered] = dark;
//    style->Colors[ImGuiCol_ScrollbarGrabActive] = darker;
//
//    style->Colors[ImGuiCol_TitleBg] = header;
//    style->Colors[ImGuiCol_TitleBgActive] = active;
//    style->Colors[ImGuiCol_TitleBgCollapsed] = background;
//
//    style->Colors[ImGuiCol_Tab] = header;
//    style->Colors[ImGuiCol_TabHovered] = hover;
//    style->Colors[ImGuiCol_TabActive] = active; // The active tab color
//    style->Colors[ImGuiCol_TabUnfocused] = header;
//    style->Colors[ImGuiCol_TabUnfocusedActive] = header; // Unfocused but active tab
//}

static void setMangoDarkTheme() {
    ImGuiIO& io = ImGui::GetIO();

    //loading segoeui font
    ImFont* font = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeui.ttf", 18.0f);
    if (font) {
        io.FontDefault = font;
    }
    else {
        io.Fonts->AddFontDefault(); //fallback
    }

    ImGuiStyle* style = &ImGui::GetStyle();

    // Mango-themed accent colors
    ImVec4 accent = ImVec4(1.00f, 0.60f, 0.22f, 1.00f); // Main mango orange
    ImVec4 accent_hover = ImVec4(1.00f, 0.68f, 0.35f, 1.00f); // Lighter for hover
    ImVec4 accent_active = ImVec4(1.00f, 0.55f, 0.15f, 1.00f); // Darker for active/pressed

    // Dark background colors
    ImVec4 bg_main = ImVec4(0.13f, 0.13f, 0.13f, 1.00f);
    ImVec4 bg_window = ImVec4(0.16f, 0.16f, 0.16f, 1.00f);
    ImVec4 bg_element = ImVec4(0.25f, 0.25f, 0.25f, 1.00f);

    // Text and borders
    ImVec4 text = ImVec4(0.95f, 0.95f, 0.95f, 1.00f);
    ImVec4 border = ImVec4(0.30f, 0.30f, 0.30f, 1.00f);

    // Refined styling for a clean and precise look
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

    // Assign all the colors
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

//function to setup imgui for ui
static void initializeImGui(GLFWwindow* window) {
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

//creating dockspace for ui windows
static void uiCreateDockspace() {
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

//creating main menu bar
static void uiCreateMainMenuBar(Stage& stage) {
    if (ImGui::BeginMainMenuBar()) {
        if (ImGui::BeginMenu("File")) {
            if (ImGui::MenuItem("New")) {}
            if (ImGui::MenuItem("Open")) {}
            if (ImGui::MenuItem("Save")) {}
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Edit")) {
            if (ImGui::MenuItem("Undo", "Ctrl + Z")) {}
            if (ImGui::MenuItem("Redo", "Ctrl + Y")) {}
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Entity")) {
            if (ImGui::MenuItem("Create Entity")) { stage.CreateEntity(); }
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Window")) {
            if (ImGui::MenuItem("Layouts")) {}
            ImGui::EndMenu();
        }
        ImGui::EndMainMenuBar();
    }
}

//drawing the UI data
static void drawImGuiData(GLFWwindow* window) {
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

//function to clear imgui before exiting
static void imGuiTerminate() {
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
}

//drawing Entity inside hierarchy
static void DrawEntityNode(Stage& stage, EntityID entityId, EntityID& selectedEntity, EntityID& entityToDelete) {
    Entity* entity = stage.GetEntity(entityId);

    if (!entity) return;

    auto transformModule = entity->GetModule<TransformModule>();

    ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth;

    if (selectedEntity == entityId) { flags |= ImGuiTreeNodeFlags_Selected; }

    bool isLeaf = transformModule->children.empty();

    if (isLeaf) { flags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen; }

    bool isOpen = ImGui::TreeNodeEx((void*)(uint64_t)entityId, flags, entity->GetName().c_str());

    if (ImGui::IsItemClicked()) { selectedEntity = entityId; }

    if (ImGui::BeginPopupContextItem()) {
        if (ImGui::MenuItem("Delete Entity")) {
            entityToDelete = entityId;
        }
        ImGui::EndPopup();
    }

    if (!isLeaf && isOpen) {
        for (EntityID childId : transformModule->children) {
            DrawEntityNode(stage, childId, selectedEntity, entityToDelete);
        }
        ImGui::TreePop();
    }
}

int main() {
    GLFWwindow *window = initializeGLFWWindow();
    if (!window) return -1;

    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    TransformProcess transformProcess;
    RenderProcess renderProcess;

    auto mainShader = std::make_shared<Shader>("resources/shaders/vertex.glsl", "resources/shaders/fragment.glsl");

    std::unordered_map<std::string, std::shared_ptr<Model>> modelCache;

    GridRenderer gridRenderer;
    Framebuffer viewportFBO(screenWidth, screenHeight);

    Stage stage;
    EntityID selectedEntity = INVALID_ENTITY_ID;
    EntityID entityToDelete = INVALID_ENTITY_ID;

    bool showGrid = true;
    float gridThickness = 1.0f;
    float lastFrame = 0.0f;

    initializeImGui(window);
    glfwSetWindowUserPointer(window, &camera);

    //Render Loop
    while (!glfwWindowShouldClose(window)) {
        //deltaTime calculation
        float currentFrame = glfwGetTime();
        float deltaTime = currentFrame - lastFrame;
        lastFrame = currentFrame;

        glfwPollEvents();

        transformProcess.Update(stage, deltaTime);

        //making new frame for imgui
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        //creating dockspace
        uiCreateDockspace();
        //creating main menu bar
        uiCreateMainMenuBar(stage);

        //hierarchy panel
        ImGui::Begin("Hierarchy");
        {
            if (ImGui::Button("Add Entity", ImVec2(ImGui::GetContentRegionAvail().x, 0.0f)))
                stage.CreateEntity();
            ImGui::Separator();
            for (EntityID id : stage.GetRootEntities()) {
                DrawEntityNode(stage, id, selectedEntity, entityToDelete);
            }
        }
        ImGui::End();

        if (entityToDelete != INVALID_ENTITY_ID) {
            if (selectedEntity == entityToDelete) {
                selectedEntity = INVALID_ENTITY_ID;
            }
            stage.DeleteEntity(entityToDelete);
            entityToDelete = INVALID_ENTITY_ID;
        }

        ImGui::Begin("Properties");
        {
            if (selectedEntity != INVALID_ENTITY_ID) {
                Entity* entity = stage.GetEntity(selectedEntity);
                if (entity) {
                    ImGui::Text("Name: %s", entity->GetName().c_str());
                    ImGui::Separator();

                    //transform module
                    if (auto transformModule = entity->GetModule<TransformModule>()) {
                        if (ImGui::CollapsingHeader("Transform Module", ImGuiTreeNodeFlags_DefaultOpen)) {
                            ImGui::DragFloat3("Position", &transformModule->Position.x, 0.1f);

                            glm::vec3 eulerAngles = glm::degrees(glm::eulerAngles(transformModule->Rotation));
                            if (ImGui::DragFloat3("Rotation", &eulerAngles.x, 1.0f)) {
                                transformModule->Rotation = glm::quat(glm::radians(eulerAngles));
                            }

                            ImGui::DragFloat3("Scale", &transformModule->Scale.x, 0.1f);
                        }
                    }

                    //render module
                    if (auto* renderModule = entity->GetModule<RenderModule>()) {
                        if (ImGui::CollapsingHeader("Render Module", ImGuiTreeNodeFlags_DefaultOpen)) {
                            ImGui::Checkbox("Visible", &renderModule->visible);

                            const char* modelName = renderModule->model ? "Model Loaded" : "None";
                            ImGui::Text("Model: %s", modelName);

                            if (ImGui::Button("Load Model...")) {
                                std::string path;
                                if (FileDialog::getPath(path)) {
                                    if (modelCache.find(path) == modelCache.end()) {
                                        auto newModel = std::make_shared<Model>();
                                        if (newModel->LoadFromFile(path)) {
                                            modelCache[path] = newModel;
                                        }
                                    }

                                    renderModule->model = modelCache[path];
                                }
                            }

                            if (renderModule->material) {
                                ImGui::ColorEdit4("Color Tint", &renderModule->material->colorTint[0]);
                            }
                        }
                    }

                    ImGui::Separator();

                    if (!entity->HasModule<RenderModule>()) {
                        if (ImGui::Button("Add Render Module")) {
                            auto& render = entity->AddModule<RenderModule>();

                            render.material = std::make_shared<Material>();
                            render.material->shader = mainShader;
                        }
                    }
                }
            }
            else {
                ImGui::Text("No entity selected.");
            }
        }
        ImGui::End();



        //3d viewport panel
        ImGui::Begin("3D Viewport", nullptr, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
        {
            ImVec2 viewportSize = ImGui::GetContentRegionAvail();

            if (ImGui::IsWindowHovered() || camera.IsInFlyMode() || camera.IsDragging()) {
                camera.Update(window, deltaTime);
            }

            if (ImGui::IsWindowHovered()) {
                float scroll = ImGui::GetIO().MouseWheel;
                if (scroll != 0.0f)
                    camera.ProcessMouseScroll(scroll);
            }

            viewportFBO.resize(viewportSize.x, viewportSize.y);
            viewportFBO.bind();

            glEnable(GL_DEPTH_TEST);
            glDepthFunc(GL_LESS);
            glClearColor(0.1f, 0.1f, 0.1f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

            ImGui::Checkbox("Show Grid", &showGrid);
            ImGui::InputFloat("Grid Thickness", &gridThickness, 1.0f, 0.0f, "%.1f");
            gridThickness = glm::clamp(gridThickness, 1.0f, 5.0f);

            if (viewportSize.x > 0 && viewportSize.y > 0) {
                glm::mat4 projM = glm::perspective(glm::radians(60.0f), viewportSize.x / viewportSize.y, 0.1f, 100.0f);
                glm::mat4 viewM = camera.GetViewMatrix();

                renderProcess.Draw(stage, viewM, projM);

                if (showGrid) {
                    glLineWidth(gridThickness);

                    glm::mat4 viewProjection = projM * viewM;
                    glm::vec3 cameraPosition = camera.GetPosition();

                    // Draw the grid
                    gridRenderer.draw(viewProjection, cameraPosition);
                }
            }
            viewportFBO.unbind();
            ImGui::Image((void*)(intptr_t)viewportFBO.getColorAttachmentID(), viewportSize, ImVec2(0, 1), ImVec2(1, 0));
        }
        ImGui::End();



        ImGui::Render();
        drawImGuiData(window);
        glfwSwapBuffers(window);
    }

    imGuiTerminate();
    glfwTerminate();
    return 0;
}