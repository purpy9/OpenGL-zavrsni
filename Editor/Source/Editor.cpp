// IMPORTANT: glad.h must be included before glfw3.h
#include <glad/glad.h>  //A loader that finds and loads modern OpenGL function pointers at runtime.
#include <glfw3.h>      //A library for creating windows, contexts, and handling user input.
#include <glm.hpp>      //A library for matrix math
#include <gtc/matrix_transform.hpp>
#include <iostream>
#include <filesystem>

#include <windows.h>
#include <commdlg.h>

#include "Core/Shader.h"
#include "Core/Model.h"

unsigned int shaderProgram;
float screenWidth = 1600.0f;
float screenHeight = 900.0f;

bool openDialogPressed = false;

Model model;

// Function to handle window resizing
static void framebuffer_size_callback(GLFWwindow* window, int width, int height) {
    glViewport(0, 0, width, height);
}

static std::wstring OpenFileDialog() {
    wchar_t szFile[MAX_PATH] = { 0 };

    OPENFILENAME ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = nullptr;
    ofn.lpstrFile = szFile;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrFilter = L"Models\0*.glb\0";
    ofn.nFilterIndex = 1;
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST;

    if (GetOpenFileNameW(&ofn)) {
        return std::wstring(ofn.lpstrFile);
    }
    return {};
}

// Function to handle input
static void processInput(GLFWwindow* window) {
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) {
        glfwSetWindowShouldClose(window, true);
    }

    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) {
        if (!openDialogPressed) {
            openDialogPressed = true;

            std::wstring path = OpenFileDialog();

            if (!path.empty()) {
                if (!model.loadFromFile(path)) {
                    std::cerr << "Failed to load model from path: " << std::endl;
                }
            }
        }
    }
    else
    {
        openDialogPressed = false;
    }
}

int main() {
    //Initializing GLFW
    glfwInit();
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    // Creating a window
    GLFWwindow* window = glfwCreateWindow(screenWidth, screenHeight, "OpenGL-Test", NULL, NULL);
    if (window == NULL) {
        std::cout << "Failed to create GLFW window" << std::endl;
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);

    //Loading GLAD
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::cout << "Failed to initialize GLAD" << std::endl;
        return -1;
    }

    glEnable(GL_DEPTH_TEST);

    Shader shader("Resources/Shaders/vertex.glsl", "Resources/Shaders/fragment.glsl");

    if (!model.loadFromFile(OpenFileDialog())) {
        std::cerr << "Failed to load model from path: " << std::endl;
        return -1;
    }

    glm::mat4 projM = glm::perspective(glm::radians(60.0f), screenWidth / screenHeight, 0.1f, 100.0f);

    glm::mat4 viewM = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 0.0f, -9.0f)); //view matrix

    glm::mat4 modelM = glm::mat4(1.0f);

    //Render Loop
    while (!glfwWindowShouldClose(window)) {
        // Input
        processInput(window);

        // Rendering commands here
        glClearColor(0.2f, 0.3f, 0.3f, 1.0f); // Dark cyan background
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        shader.use();

        // Spin around world Y axis based on time
        modelM = glm::rotate(glm::mat4(1.0f), (float)glfwGetTime() * glm::radians(25.0f), glm::vec3(0.0f, 1.0f, 0.0f));

        glm::mat4 mvp = projM * viewM * modelM;
        shader.setMat4("uMVP", mvp);
        shader.setMat4("uModelMatrix", modelM); // Pass model matrix for lighting
        shader.setFloat("uTime", (float)glfwGetTime()); // Pass time to shader

        model.Draw(shader);

        // Swap buffers and poll IO events
        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    glfwTerminate();
    return 0;
}