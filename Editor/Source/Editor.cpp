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
#include "Core/Material.h"
#include "Core/TransformProcess.h"
#include "Core/RenderProcess.h"

#include "Core/EventBus.h"
#include "Core/AssetManager.h"
#include "Core/ModelLoader.h"
#include "Core/ImageLoader.h"

//global variables
static GLFWwindow* window = nullptr;
static EventBus eventBus;
static AssetManager assetManager(eventBus);

int screenWidth = 1280;
int screenHeight = 720;
Camera camera(glm::vec3(0.0f, 0.0f, 15.0f));

enum class Tool { Select, Move, Rotate, Scale };

Tool currentTool = Tool::Select;
std::vector<EntityID> selectedEntities;
EntityID entityToDelete = INVALID_ENTITY_ID;
EntityID lastSelectedEntity = INVALID_ENTITY_ID;
char entityNameBuffer[128] = "";

bool showGrid = true;
float gridThickness = 1.0f;
bool isDraggingSelection = false;
ImVec2 selectionStartPos;

std::unordered_map<std::string, std::shared_ptr<Model>> modelCache;
Stage stage;
EntityID entityPendingModelLoad = INVALID_ENTITY_ID;

static void setMangoDarkTheme();



struct RenameBuffer {
	EntityID entityId = INVALID_ENTITY_ID;
	char buffer[128] = "";
	bool isActive = false;
	bool focusRequested = false;
} renameState;

static void onModelLoaded(const AssetLoadedEvent<ModelAsset>& event) {
	std::cout << "EVENT: Model data received for: " << event.asset->path << std::endl;

	// Check if a model for this path is already cached
	if (modelCache.find(event.asset->path) == modelCache.end()) {
		// Create the GPU-backed Model from the loaded asset data
		auto renderableModel = std::make_shared<Model>(event.asset);
		modelCache[event.asset->path] = renderableModel;
	}

	// Assign the new model to the entity that requested it
	if (entityPendingModelLoad != INVALID_ENTITY_ID) {
		Entity* entity = stage.GetEntity(entityPendingModelLoad);
		if (entity && entity->HasModule<RenderModule>()) {
			entity->GetModule<RenderModule>()->model = modelCache[event.asset->path];
		}
		entityPendingModelLoad = INVALID_ENTITY_ID; // Reset pending state
	}
}

static void initializeAssetSystem() {
	std::cout << "--- Registering Asset Loaders ---" << std::endl;
	assetManager.registerLoader(std::make_unique<GltfLoader>());
	assetManager.registerLoader(std::make_unique<ObjLoader>());
	//assetManager.registerLoader(std::make_unique<FbxLoader>());
	assetManager.registerLoader(std::make_unique<ImageLoader>());
	std::cout << "--- Registration Complete ---" << std::endl;

	eventBus.Subscribe<AssetLoadedEvent<ModelAsset>>(nullptr, onModelLoaded);
}

static void framebuffer_size_callback(GLFWwindow* window, int width, int height) {
	glViewport(0, 0, width, height);
}

static void setWindowIcon(const std::string& filename) {
	GLFWimage images[1];
	int channels;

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

static void createMainMenuBar(Stage& stage) {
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
			ImGui::EndMenu();
		}
		if (ImGui::BeginMenu("Entity")) {
			if (ImGui::MenuItem("Create Entity")) {
				stage.CreateEntity();
			}
			ImGui::EndMenu();
		}
		if (ImGui::BeginMenu("Tools")) {
			if (ImGui::MenuItem("Select", "Q", currentTool == Tool::Select)) {
				currentTool = Tool::Select;
			}
			if (ImGui::MenuItem("Move", "W", currentTool == Tool::Move)) {
				currentTool = Tool::Move;
			}
			if (ImGui::MenuItem("Rotate", "E", currentTool == Tool::Rotate)) {
				currentTool = Tool::Rotate;
			}
			if (ImGui::MenuItem("Scale", "R", currentTool == Tool::Scale)) {
				currentTool = Tool::Scale;
			}
			ImGui::EndMenu();
		}
		if (ImGui::BeginMenu("Window")) {
			if (ImGui::MenuItem("Layouts")) {}
			ImGui::EndMenu();
		}
		ImGui::EndMainMenuBar();
	}
}

static void denderImGuiFrame() {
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

static bool toolbarButton(const char* label, Tool buttonTool, Tool& currentTool) {
	bool isSelected = currentTool == buttonTool;

	if (isSelected) {
		ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyle().Colors[ImGuiCol_ButtonActive]);
	}

	if (ImGui::Button(label)) {
		currentTool = buttonTool;
	}

	if (isSelected) {
		ImGui::PopStyleColor(1);
	}

	return true;
}

static void drawToolbar(const ImVec2& viewportTopLeft) {
	ImGui::SetCursorScreenPos(ImVec2(viewportTopLeft.x + 10, viewportTopLeft.y + 10));

	ImDrawList* draw_list = ImGui::GetWindowDrawList();
	ImVec2 controls_start_pos = ImGui::GetCursorScreenPos();
	draw_list->AddRectFilled(controls_start_pos, ImVec2(controls_start_pos.x + 508, controls_start_pos.y + 38),
		IM_COL32(41, 41, 41, 180), 5.0f);

	ImGui::SetCursorScreenPos(ImVec2(viewportTopLeft.x + 15, viewportTopLeft.y + 15));

	toolbarButton("Select (Q)", Tool::Select, currentTool);
	ImGui::SameLine();
	toolbarButton("Move (W)", Tool::Move, currentTool);
	ImGui::SameLine();
	toolbarButton("Rotate (E)", Tool::Rotate, currentTool);
	ImGui::SameLine();
	toolbarButton("Scale (R)", Tool::Scale, currentTool);
	ImGui::SameLine();

	ImGui::Separator();
	ImGui::SameLine();

	ImGui::Checkbox("Grid", &showGrid);
	ImGui::SameLine();
	ImGui::PushItemWidth(100.0f);
	ImGui::SliderFloat("##GridThickness", &gridThickness, 1.0f, 5.0f, "%.1f");
	ImGui::PopItemWidth();
}

static void processToolShortcuts() {
	if (!ImGui::GetIO().WantTextInput) {
		if (ImGui::IsKeyPressed(ImGuiKey_Q)) {
			currentTool = Tool::Select;
		}
		else if (ImGui::IsKeyPressed(ImGuiKey_W)) {
			currentTool = Tool::Move;
		}
		else if (ImGui::IsKeyPressed(ImGuiKey_E)) {
			currentTool = Tool::Rotate;
		}
		else if (ImGui::IsKeyPressed(ImGuiKey_R)) {
			currentTool = Tool::Scale;
		}
	}
}

static void syncEntityName(Entity* entity) {
	if (!entity) return;

	// Check if this is a different entity or name has changed
	bool needsUpdate = false;

	if (selectedEntities.empty()) {
		EntityID currentEntity = selectedEntities.back();
		if (currentEntity != lastSelectedEntity) {
			needsUpdate = true;
			lastSelectedEntity = currentEntity;
		}
		else if (strcmp(entityNameBuffer, entity->GetName().c_str()) != 0) {
			needsUpdate = true;
		}
	}

	if (needsUpdate) {
		strncpy(entityNameBuffer, entity->GetName().c_str(), sizeof(entityNameBuffer) - 1);
		entityNameBuffer[sizeof(entityNameBuffer) - 1] = '\0';
	}
}

static void drawEntityNode(Stage& stage, EntityID entityId) {
	Entity* entity = stage.GetEntity(entityId);
	if (!entity) return;

	auto transformModule = entity->GetModule<TransformModule>();

	ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth;

	bool isSelected = (std::find(selectedEntities.begin(), selectedEntities.end(), entityId) != selectedEntities.end());

	if (isSelected) {
		flags |= ImGuiTreeNodeFlags_Selected;
	}

	bool isLeaf = transformModule->children.empty();

	if (isLeaf) {
		flags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen;
	}

	// Handle renaming
	bool isRenaming = (renameState.isActive && renameState.entityId == entityId);

	if (isRenaming) {
		if (renameState.focusRequested) {
			ImGui::SetKeyboardFocusHere();
			renameState.focusRequested = false;
		}

		ImGui::PushItemWidth(-1);
		if (ImGui::InputText("##rename", renameState.buffer, sizeof(renameState.buffer),
			ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll)) {
			// Apply the new name
			entity->SetName(std::string(renameState.buffer));
			// Sync with properties panel
			if (isSelected) {
				syncEntityName(entity);
			}
			renameState.isActive = false;
		}
		ImGui::PopItemWidth();

		// Cancel renaming on Escape
		if (ImGui::IsKeyPressed(ImGuiKey_Escape)) {
			renameState.isActive = false;
		}

		// Cancel renaming if clicked outside
		if (!ImGui::IsItemActive() && ImGui::IsMouseClicked(0)) {
			renameState.isActive = false;
		}
	}
	else {
		// Normal tree node display
		bool isOpen = ImGui::TreeNodeEx((void*)(uint64_t)entityId, flags, entity->GetName().c_str());

		// Handle single click selection
		if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen()) {
			if (!ImGui::GetIO().KeyCtrl) {
				selectedEntities.clear();
			}

			if (isSelected) {
				selectedEntities.erase(std::remove(selectedEntities.begin(), selectedEntities.end(), entityId),
					selectedEntities.end());
			}
			else {
				selectedEntities.push_back(entityId);
			}
		}

		// Handle double click for renaming
		if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(0)) {
			renameState.entityId = entityId;
			renameState.isActive = true;
			renameState.focusRequested = true;
			strncpy(renameState.buffer, entity->GetName().c_str(), sizeof(renameState.buffer) - 1);
			renameState.buffer[sizeof(renameState.buffer) - 1] = '\0';
		}

		// Drag and drop source
		if (ImGui::BeginDragDropSource()) {
			ImGui::SetDragDropPayload("HIERARCHY_ENTITY", &entityId, sizeof(EntityID));
			ImGui::Text("%s", entity->GetName().c_str());
			ImGui::EndDragDropSource();
		}

		// Drag and drop target
		if (ImGui::BeginDragDropTarget()) {
			if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("HIERARCHY_ENTITY")) {
				EntityID childId = *(const EntityID*)payload->Data;
				stage.SetParent(childId, entityId);
			}
			ImGui::EndDragDropTarget();
		}

		// Context menu
		if (ImGui::BeginPopupContextItem()) {
			if (ImGui::MenuItem("Rename")) {
				renameState.entityId = entityId;
				renameState.isActive = true;
				renameState.focusRequested = true;
				strncpy(renameState.buffer, entity->GetName().c_str(), sizeof(renameState.buffer) - 1);
				renameState.buffer[sizeof(renameState.buffer) - 1] = '\0';
			}
			if (ImGui::MenuItem("Delete Entity")) {
				entityToDelete = entityId;
			}
			ImGui::EndPopup();
		}

		// Draw children if node is open
		if (isOpen && !isLeaf) {
			auto childrenCopy = transformModule->children;
			for (EntityID childId : childrenCopy) {
				drawEntityNode(stage, childId);
			}
			ImGui::TreePop();
		}
	}
}

static void drawHierarchyPanel(Stage& stage) {
	ImGui::Begin("Hierarchy");
	{
		if (ImGui::Button("Add Entity", ImVec2(ImGui::GetContentRegionAvail().x, 0.0f))) {
			stage.CreateEntity();
		}
		ImGui::Separator();

		auto rootEntitiesCopy = stage.GetRootEntities();
		for (EntityID id : rootEntitiesCopy) {
			drawEntityNode(stage, id);
		}

		// Empty space for dropping entities to make them root
		ImVec2 regionAvail = ImGui::GetContentRegionAvail();
		ImGui::Dummy(regionAvail);

		if (ImGui::BeginDragDropTarget()) {
			if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("HIERARCHY_ENTITY")) {
				EntityID childId = *(const EntityID*)payload->Data;
				stage.SetParent(childId, INVALID_ENTITY_ID);
			}
			ImGui::EndDragDropTarget();
		}

		// Delete key handling
		if (ImGui::IsKeyPressed(ImGuiKey_Delete) && !selectedEntities.empty() && !ImGui::GetIO().WantTextInput) {
			for (EntityID id : selectedEntities) {
				stage.DeleteEntity(id);
			}
			selectedEntities.clear();
		}
	}
	ImGui::End();

	// Handle deferred entity deletion
	if (entityToDelete != INVALID_ENTITY_ID) {
		stage.DeleteEntity(entityToDelete);
		selectedEntities.erase(
			std::remove(selectedEntities.begin(), selectedEntities.end(), entityToDelete),
			selectedEntities.end()
		);
		entityToDelete = INVALID_ENTITY_ID;
	}
}

static void drawPropertiesPanel(std::shared_ptr<Shader> mainShader) {

	ImGui::Begin("Properties");
	{
		if (!selectedEntities.empty()) {
			Entity* entity = stage.GetEntity(selectedEntities.back());
			if (entity) {
				if (selectedEntities.size() > 1) {
					ImGui::Text("%zu entities selected", selectedEntities.size());
				}

				// Sync name buffer
				syncEntityName(entity);

				// Editable name field
				ImGui::Text("Name:");
				ImGui::SameLine();

				ImGui::PushItemWidth(-1);
				if (ImGui::InputText("##EntityName", entityNameBuffer, sizeof(entityNameBuffer),
					ImGuiInputTextFlags_EnterReturnsTrue)) {
					entity->SetName(std::string(entityNameBuffer));
				}
				ImGui::PopItemWidth();

				ImGui::Separator();

				// Transform Module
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

				// Render Module
				if (auto* renderModule = entity->GetModule<RenderModule>()) {
					if (ImGui::CollapsingHeader("Render Module", ImGuiTreeNodeFlags_DefaultOpen)) {
						ImGui::Checkbox("Visible", &renderModule->visible);

						const char* modelName = renderModule->model ? "Model Loaded" : "None";
						ImGui::Text("Model: %s", modelName);

						if (ImGui::Button("Load Model...")) {
							std::string path;
							if (FileDialog::getPath(path)) {
								// Set which entity is waiting for this model load
								entityPendingModelLoad = entity->GetId();
								// Asynchronously ask the AssetManager to load the file
								assetManager.loadAsset(path);
							}
						}

						if (renderModule->material) {
							ImGui::ColorEdit4("Color Tint", &renderModule->material->colorTint[0]);
						}
					}
				}


				ImGui::Separator();

				// Add module button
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
}

static void processViewportSelection(Stage& stage,
	const ImVec2& viewportContentStart, const ImVec2& viewportPanelSize,
	const glm::mat4& projM, const glm::mat4& viewM, bool isOverGizmo) {

	if (currentTool == Tool::Select && ImGui::IsWindowHovered() && !camera.IsDragging()) {
		if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !isOverGizmo) {
			selectionStartPos = ImGui::GetMousePos();
			isDraggingSelection = true;
		}

		if (isDraggingSelection) {
			ImVec2 currentMousePos = ImGui::GetMousePos();
			ImDrawList* draw_list = ImGui::GetWindowDrawList();
			draw_list->AddRect(selectionStartPos, currentMousePos,
				IM_COL32(255, 140, 38, 255));
			draw_list->AddRectFilled(selectionStartPos, currentMousePos,
				IM_COL32(255, 153, 56, 50));
		}

		if (ImGui::IsMouseReleased(ImGuiMouseButton_Left) && isDraggingSelection) {
			isDraggingSelection = false;

			if (!ImGui::GetIO().KeyCtrl) {
				selectedEntities.clear();
			}

			// Calculate selection rectangle
			ImVec2 mousePos = ImGui::GetMousePos();
			ImVec2 rectMin(ImMin(selectionStartPos.x, mousePos.x),
				ImMin(selectionStartPos.y, mousePos.y));
			ImVec2 rectMax(ImMax(selectionStartPos.x, mousePos.x),
				ImMax(selectionStartPos.y, mousePos.y));
			ImRect selectionRect(rectMin, rectMax);

			// Check entities in selection
			const auto& allEntities = stage.GetEntities();
			for (auto const& [id, entity] : allEntities) {
				if (auto* transform = entity->GetModule<TransformModule>()) {
					glm::vec4 posWorld = transform->WorldMatrix * glm::vec4(0.0f, 0.0f, 0.0f, 1.0f);
					glm::mat4 VP = projM * viewM;
					glm::vec4 clipSpacePos = VP * posWorld;

					if (clipSpacePos.w > 0) {
						glm::vec3 ndcSpacePos = glm::vec3(clipSpacePos) / clipSpacePos.w;
						ImVec2 screenPos;
						screenPos.x = viewportContentStart.x +
							(ndcSpacePos.x + 1.0f) * viewportPanelSize.x / 2.0f;
						screenPos.y = viewportContentStart.y +
							(1.0f - ndcSpacePos.y) * viewportPanelSize.y / 2.0f;

						if (selectionRect.Contains(screenPos)) {
							if (std::find(selectedEntities.begin(), selectedEntities.end(), id)
								== selectedEntities.end()) {
								selectedEntities.push_back(id);
							}
						}
					}
				}
			}
		}
	}
	else {
		isDraggingSelection = false;
	}
}

static void processGizmo(Stage& stage,
	const ImVec2& viewportContentStart, const ImVec2& viewportPanelSize,
	const glm::mat4& viewM, const glm::mat4& projM) {

	if (!selectedEntities.empty() && currentTool != Tool::Select) {
		ImGuizmo::SetDrawlist(ImGui::GetWindowDrawList());
		ImGuizmo::SetOrthographic(false);
		ImGuizmo::SetRect(viewportContentStart.x, viewportContentStart.y,
			viewportPanelSize.x, viewportPanelSize.y);

		Entity* entity = stage.GetEntity(selectedEntities.back());
		if (entity) {
			auto transform = entity->GetModule<TransformModule>();
			glm::mat4 entityMatrix = transform->WorldMatrix;

			ImGuizmo::OPERATION operation;
			switch (currentTool) {
			case Tool::Move:   operation = ImGuizmo::TRANSLATE; break;
			case Tool::Rotate: operation = ImGuizmo::ROTATE; break;
			case Tool::Scale:  operation = ImGuizmo::SCALE; break;
			default:          operation = ImGuizmo::TRANSLATE; break;
			}

			ImGuizmo::Manipulate(glm::value_ptr(viewM),
				glm::value_ptr(projM),
				operation, ImGuizmo::WORLD,
				glm::value_ptr(entityMatrix));

			if (ImGuizmo::IsUsing()) {
				// Calculate parent world matrix
				glm::mat4 parentWorldMatrix = glm::mat4(1.0f);
				Entity* parent = stage.GetEntity(transform->Parent);
				if (parent) {
					if (auto parentTransform = parent->GetModule<TransformModule>()) {
						parentWorldMatrix = parentTransform->WorldMatrix;
					}
				}

				// Calculate new local transform
				glm::mat4 newLocalMatrix = glm::inverse(parentWorldMatrix) * entityMatrix;

				// Decompose and apply
				glm::vec3 scale, position, skew;
				glm::quat rotation;
				glm::vec4 perspective;
				glm::decompose(newLocalMatrix, scale, rotation, position, skew, perspective);

				transform->Position = position;
				transform->Rotation = rotation;
				transform->Scale = scale;
			}
		}
	}
}

static void drawViewportPanel(Stage& stage,
	Framebuffer& viewportFBO, RenderProcess& renderProcess,
	GridRenderer& gridRenderer, float deltaTime) {

	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
	ImGui::Begin("3D Viewport", nullptr, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
	{
		ImVec2 viewportContentStart = ImGui::GetCursorScreenPos();
		ImVec2 viewportPanelSize = ImGui::GetContentRegionAvail();
		ImVec2 windowPos = ImGui::GetWindowPos();
		ImVec2 viewportMin = ImVec2(windowPos.x, windowPos.y + ImGui::GetFrameHeight());

		bool isViewportFocused = ImGui::IsWindowFocused();
		bool isViewportHovered = ImGui::IsWindowHovered();

		// Gizmo state
		bool isUsingGizmo = ImGuizmo::IsUsing();
		bool isOverGizmo = ImGuizmo::IsOver();

		// Camera input
		bool canCameraUpdate = isViewportFocused && !isUsingGizmo && !isOverGizmo;
		camera.UpdateInput(glfwGetCurrentContext(), deltaTime, canCameraUpdate);

		// Mouse scroll
		if (isViewportHovered && !isUsingGizmo) {
			camera.ProcessMouseScroll(ImGui::GetIO().MouseWheel);
		}

		if (viewportPanelSize.x > 0 && viewportPanelSize.y > 0) {
			// Render scene to framebuffer
			viewportFBO.resize((uint32_t)viewportPanelSize.x, (uint32_t)viewportPanelSize.y);
			viewportFBO.bind();

			glEnable(GL_DEPTH_TEST);
			glClearColor(0.1f, 0.1f, 0.1f, 1.0f);
			glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

			glm::mat4 projM = glm::perspective(glm::radians(60.0f),
				viewportPanelSize.x / viewportPanelSize.y, 0.1f, 100.0f);
			glm::mat4 viewM = camera.GetViewMatrix();

			// Render entities
			renderProcess.Draw(stage, viewM, projM);

			// Render grid
			if (showGrid) {
				gridThickness = glm::clamp(gridThickness, 1.0f, 5.0f);
				glLineWidth(gridThickness);
				glm::mat4 viewProjection = projM * viewM;
				gridRenderer.draw(viewProjection, camera.GetPosition());
			}

			viewportFBO.unbind();

			// Display framebuffer texture
			ImGui::Image((void*)(intptr_t)viewportFBO.getColorAttachmentID(),
				viewportPanelSize, ImVec2(0, 1), ImVec2(1, 0));

			// Process selection box
			processViewportSelection(stage, viewportContentStart, viewportPanelSize, projM, viewM, isOverGizmo);

			// Process gizmo
			processGizmo(stage, viewportContentStart, viewportPanelSize, viewM, projM);

			// Draw toolbar
			drawToolbar(viewportMin);
		}
	}
	ImGui::End();
	ImGui::PopStyleVar();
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

int main() {
	initializeAssetSystem();

	window = initializeGLFWWindow();
	if (!window) return -1;

	//initializing imgui and glfw
	initializeImGui();
	glfwSetWindowUserPointer(window, &camera);

	//core stuff
	TransformProcess transformProcess;
	RenderProcess renderProcess;
	auto mainShader = std::make_shared<Shader>("resources/shaders/vertex.glsl", "resources/shaders/fragment.glsl");
	GridRenderer gridRenderer;
	Framebuffer viewportFBO(screenWidth, screenHeight);

	float lastFrame = 0.0f;

	//main loop
	while (!glfwWindowShouldClose(window)) {
		//calculating delta time
		float deltaTime = deltaTimeCalculation(lastFrame);

		glfwPollEvents();

		//updating camera
		transformProcess.Update(stage, deltaTime);

		//making new ui frame
		newUiFrame();

		//processing shortcuts
		processToolShortcuts();

		//ui layouts
		createDockspace();
		createMainMenuBar(stage);

		//drawing panels
		drawHierarchyPanel(stage);
		drawPropertiesPanel(mainShader);

		drawViewportPanel(stage, viewportFBO, renderProcess, gridRenderer, deltaTime);

		//render ui
		ImGui::Render();
		denderImGuiFrame();

		glfwSwapBuffers(window);
	}

	//cleanup
	glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
	imGuiTerminate();
	glfwTerminate();
	return 0;
}