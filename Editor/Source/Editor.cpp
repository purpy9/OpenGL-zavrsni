                                        // IMPORTANT: glad.h must be included before glfw3.h
#include <glad/glad.h>                  //loader that finds and loads modern OpenGL function pointers at runtime.
#include <glfw3.h>                      //library for creating windows, contexts, and handling user input.
#include <glm.hpp>                      //library for matrix math
#include <gtc/matrix_transform.hpp>     //library for matrix transformation
#include <iostream>                     //library for input/output to console

#include "imgui.h"                      //library for ui elements
#include "imgui_impl_glfw.h"            //library for ui in glfw
#include "imgui_impl_opengl3.h"         //library for ui in opengl

#include "Core/Shader.h"                //Shader header file
#include "Core/Model.h"                 //Model header file
#include "Core/FileDialog.h"            //File dialog header file

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>                  //Header file for loading images - temp

unsigned int shaderProgram;
float screenWidth = 1280.0f;
float screenHeight = 720.0f;
Model model;

//function to handle window resizing
static void framebuffer_size_callback(GLFWwindow* window, int width, int height) {
    glViewport(0, 0, width, height);
}

//function to handle input
static void processInput(GLFWwindow* window) {
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) {
        glfwSetWindowShouldClose(window, true);
    }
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
    ImGui::StyleColorsDark();
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 330");
}

//function to clear imgui before exiting
static void finalizeImGui() {
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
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

int main() {
    GLFWwindow *window = initializeGLFWWindow();

    glEnable(GL_DEPTH_TEST);

    Shader shader("Resources/Shaders/vertex.glsl", "Resources/Shaders/fragment.glsl");

    glm::mat4 viewM = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 0.0f, -9.0f)); //view matrix

    initializeImGui(window);
    glm::vec4 objectColor(1.0f, 0.0f, 1.0f, 1.0f);
    float modelScale = 1.0f;

    //Render Loop
    while (!glfwWindowShouldClose(window)) {
        // Input
        processInput(window);

        // Rendering commands here
        glClearColor(24.0f/255.0f, 24.0f / 255.0f, 24.0f / 255.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        //Making new frame for imgui
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        ImGui::SetNextWindowSize(ImVec2(300, 150), ImGuiCond_Appearing);
        ImGui::Begin("Object properties");

        if (ImGui::Button("Load model", ImVec2(100, 25))) {
            std::string path;
            if (FileDialog::getPath(path)) {
                model.loadFromFile(path);

                objectColor = glm::vec4(1.0f, 0.0f, 1.0f, 1.0f);;
                modelScale = 1.0f;
            }
        }

        ImGui::ColorEdit4("Color", &objectColor[0]);
        ImGui::SliderFloat("Model Scale", &modelScale, 0.1f, 5.0f);
        ImGui::End();

        shader.use();

        int fbWidth, fbHeight;
        glfwGetFramebufferSize(window, &fbWidth, &fbHeight);
        glViewport(0, 0, fbWidth, fbHeight);
        glm::mat4 projM = glm::perspective(glm::radians(60.0f), (float)fbWidth / (float)fbHeight, 0.1f, 100.0f);

        glm::mat4 modelM = glm::mat4(1.0f);
        modelM = glm::rotate(modelM, (float)glfwGetTime() * glm::radians(25.0f), glm::vec3(0.0f, 1.0f, 0.0f));
        modelM = glm::scale(modelM, glm::vec3(modelScale));

        glm::mat4 mvp = projM * viewM * modelM;

        shader.setMat4("uMVP", mvp);
        shader.setMat4("uModelMatrix", modelM);
        shader.setFloat("uTime", (float)glfwGetTime());
        shader.setVec3("uColor", glm::vec3(objectColor));

        model.Draw(shader);

        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        // Swap buffers and poll IO events
        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    finalizeImGui();
    glfwTerminate();
    return 0;
}