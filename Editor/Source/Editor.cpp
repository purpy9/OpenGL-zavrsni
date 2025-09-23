// IMPORTANT: glad.h must be included before glfw3.h
#include <glad/glad.h>  //A loader that finds and loads modern OpenGL function pointers at runtime.
#include <glfw3.h>      //A library for creating windows, contexts, and handling user input.
#include <glm.hpp>      //A library for matrix math
#include <gtc/matrix_transform.hpp>
#include <iostream>
#include <filesystem>

#include "Core/Shader.h"
#include "Core/Model.h"

unsigned int shaderProgram;
float screenWidth = 1600.0f;
float screenHeight = 900.0f;

// Function to handle window resizing
void static framebuffer_size_callback(GLFWwindow* window, int width, int height) {
    glViewport(0, 0, width, height);
}

// Function to handle input
void static processInput(GLFWwindow* window) {
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) {
        glfwSetWindowShouldClose(window, true);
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

    Model model;

    if (!model.loadFromFile("Resources/Models/goodMic1.glb")) {
        std::cerr << "Failed to load model from path: " << "Resources/Models/goodMic1.glb" << std::endl;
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