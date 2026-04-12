#include "Application.h"
#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include "ImGuizmo.h"
#include "stb_image.h"

#include "../System/JobSystem.h"

#include <iostream>

namespace Mango {
	Application::Application(const std::string& name, int width, int height)
		: m_Name(name), m_Width(width), m_Height(height) {}

	Application::~Application() {}

	void Application::Run() {
		if (!InitWindow()) return;
		InitImGui();

		Mango::JobSystem::Initialize();

		glfwSetWindowUserPointer(m_Window, this);
		glfwSetFramebufferSizeCallback(m_Window, WindowResizeCallback);

		OnInit();

		while (!glfwWindowShouldClose(m_Window)) {
			glfwPollEvents();
			ProcessFrame();
		}

		OnShutdown();

		Mango::JobSystem::Shutdown();

		glfwSetInputMode(m_Window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
		ImGui_ImplOpenGL3_Shutdown();
		ImGui_ImplGlfw_Shutdown();
		ImGui::DestroyContext();
		glfwTerminate();
	}

	void Application::ProcessFrame() {
		float currentFrame = (float)glfwGetTime();
		float deltaTime = currentFrame - m_LastFrameTime;
		m_LastFrameTime = currentFrame;

		OnUpdate(deltaTime);

		BeginFrame();
		OnUIRender();
		EndFrame();

		glfwSwapBuffers(m_Window);
	}

	void Application::WindowResizeCallback(GLFWwindow* window, int width, int height) {
		Application* app = static_cast<Application*>(glfwGetWindowUserPointer(window));
		if (app && width > 0 && height > 0) {
			app->m_Width = width;
			app->m_Height = height;

			glViewport(0, 0, width, height);

			app->ProcessFrame();
		}
	}

	bool Application::InitWindow() {
		if (!glfwInit()) {
			std::cerr << "Failed to initialize GLFW\n";
			return false;
		}

		glfwWindowHint(GLFW_SAMPLES, 8);
		glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
		glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
		glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
		glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

		m_Window = glfwCreateWindow(m_Width, m_Height, m_Name.c_str(), nullptr, nullptr);
		if (!m_Window) {
			std::cerr << "Failed to create GLFW window\n";
			glfwTerminate();
			return false;
		}
		
		glfwMakeContextCurrent(m_Window);
		glfwSetWindowUserPointer(m_Window, this);

		GLFWimage images[1];
		int channels = 0;
		images[0].pixels = stbi_load("resources/icons/my_icon.png", &images[0].width, &images[0].height, &channels, 4);
		if (images[0].pixels) {
			glfwSetWindowIcon(m_Window, 1, images);
			stbi_image_free(images[0].pixels);
		}

		if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
			std::cerr << "Failed to initialize GLAD\n";
			return false;
		}

		glEnable(GL_DEPTH_TEST);
		glDepthFunc(GL_LESS);
		glEnable(GL_BLEND);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

		return true;
	}

	void Application::InitImGui() {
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

		ImGui_ImplGlfw_InitForOpenGL(m_Window, true);
		ImGui_ImplOpenGL3_Init("#version 330");
		SetDarkTheme();
	}

	void Application::BeginFrame() {
		ImGui_ImplOpenGL3_NewFrame();
		ImGui_ImplGlfw_NewFrame();
		ImGui::NewFrame();
		ImGuizmo::BeginFrame();
	}

	void Application::EndFrame() {
		ImGui::Render();
		int displayW, displayH;
		glfwGetFramebufferSize(m_Window, &displayW, &displayH);
		glViewport(0, 0, displayW, displayH);

		glClearColor(0.09f, 0.09f, 0.09f, 1.0f);
		glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

		ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

		if (ImGui::GetIO().ConfigFlags & ImGuiConfigFlags_ViewportsEnable) {
			GLFWwindow* backup_current_context = glfwGetCurrentContext();
			ImGui::UpdatePlatformWindows();
			ImGui::RenderPlatformWindowsDefault();
			glfwMakeContextCurrent(backup_current_context);
		}
	}

	void Application::SetDarkTheme() {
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

		//ImGui::StyleColorsDark();
	}
}