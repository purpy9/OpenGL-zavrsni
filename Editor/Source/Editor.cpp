#include <glad/glad.h>                  //loader for modern OpenGL function pointers
#include <glfw3.h>                      //library for creating windows, contexts, and handling user input

#define GLM_ENABLE_EXPERIMENTAL
#include <glm.hpp>                      //library for matrix math
#include <gtc/matrix_transform.hpp>     //library for matrix transformation
#include <gtc/quaternion.hpp>

#include <iostream>                     //library for input/output to console
#include <memory>

#include "imgui.h"                      //core imgui library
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
    glfwInit();
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    // Creating a window
    GLFWwindow* window = glfwCreateWindow(screenWidth, screenHeight, "Mango Engine - ver1.0", NULL, NULL);
    if (window == NULL) {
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

//function to setup imgui for ui
static void initializeImGui(GLFWwindow* window) {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO(); (void)io;

    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;

    ImGui::StyleColorsClassic();

    ImGuiStyle& style = ImGui::GetStyle();
    if (io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable) {
        style.WindowRounding = 0.0f;
        style.Colors[ImGuiCol_WindowBg].w = 1.0f;
    }

    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 330");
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
static void DrawEntityNode(Stage& stage, EntityID entityId, EntityID& selectedEntity) {
    Entity* entity = stage.GetEntity(entityId);

    if (!entity) return;

    auto transformModule = entity->GetModule<TransformModule>();

    ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth;

    if (selectedEntity == entityId) { flags |= ImGuiTreeNodeFlags_Selected; }

    bool isLeaf = transformModule->children.empty();

    if (isLeaf) { flags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen; }

    bool isOpen = ImGui::TreeNodeEx((void*)(uint64_t)entityId, flags, entity->GetName().c_str());

    if (ImGui::IsItemClicked()) { selectedEntity = entityId; }

    if (!isLeaf && isOpen) {
        for (EntityID childId : transformModule->children) {
            DrawEntityNode(stage, childId, selectedEntity);
        }
        ImGui::TreePop();
    }
}

int main() {
    GLFWwindow *window = initializeGLFWWindow();
    if (!window) return -1;

    glEnable(GL_DEPTH_TEST);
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
                DrawEntityNode(stage, id, selectedEntity);
            }
        }
        ImGui::End();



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

                            // Convert quaternion to Euler angles in degrees for the UI
                            glm::vec3 eulerAngles = glm::degrees(glm::eulerAngles(transformModule->Rotation));

                            // Create a drag float UI for the Euler angles. It returns true if the value changes.
                            if (ImGui::DragFloat3("Rotation", &eulerAngles.x, 1.0f)) {
                                // If the user changes the values, convert degrees back to a quaternion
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