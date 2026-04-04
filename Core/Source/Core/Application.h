#ifndef APPLICATION_H
#define APPLICATION_H

#include <string>
#include <glad/glad.h>
#include <glfw3.h>

namespace Mango {
	class Application {
	public:
		Application(const std::string& name = "Mango Engine", int width = 1280, int height = 720);
		virtual ~Application();

		void Run();

		virtual void OnInit() {}
		virtual void OnUpdate(float deltaTime) {}
		virtual void OnUIRender() {}
		virtual void OnShutdown() {}

	protected:
		GLFWwindow* m_Window = nullptr;
		int m_Width;
		int m_Height;
		std::string m_Name;

	private:
		bool InitWindow();
		void InitImGui();
		void BeginFrame();
		void EndFrame();
		void SetDarkTheme();

		void ProcessFrame();

		static void WindowResizeCallback(GLFWwindow* window, int width, int height);

		float m_LastFrameTime = 0.0f;
	};
}

#endif // !APPLICATION_H