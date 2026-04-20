#ifndef MANGOEDITOR_H
#define MANGOEDITOR_H

#include "Core/Assets/AssetEvents.h"
#include "Core/Assets/AssetManager.h"
#include "Core/Assets/ModelAsset.h"
#include "Core/Commands/CommandHistory.h"
#include "Core/ECS/Stage.h"
#include "Core/Editor/PanelManager.h"
#include "Core/Editor/ClipboardManager.h"
#include "Core/Editor/EditorCamera.h"
#include "Core/Editor/ViewportPanel.h"
#include "Core/Editor/GamePanel.h"
#include "Core/Engine/Application.h"
#include "Core/Engine/EventBus.h"
#include "Core/Engine/ProjectSettings.h"
#include "Core/System/AudioProcess.h"

#include <memory>

class TransformProcess;
class RenderProcess;
class PhysicsProcess;
class GridRenderer;
class Framebuffer;
class Shader;
class Model;
class ScriptProcess;

namespace Mango { class DebugRenderer; }

enum class StageState {
	Edit,
	Play,
	Pause
};

class MangoEditor : public Mango::Application {
public:
	MangoEditor();
	~MangoEditor() override;

	void OnInit() override;
	void OnUpdate(float deltaTime) override;
	void OnUIRender() override;
	void OnShutdown() override;

	void OnModelLoaded(const AssetLoadedEvent<ModelAsset>& event);
	void OnAssetSelected(const AssetSelectedEvent& event);

private:
	void InitStage();

	void CollectAssetsRecursive(const std::string& directory);
	bool LoadAssetsIncremental();

	void DrawLoadingScreen();
	void CreateDockspace();
	void CreateMainMenuBar();
	void CreateToolbar();
	void DrawProjectSettingsWindow();

	void ProcessToolShortcuts();
	void ProcessClipboardShortcuts();
	void ProcessUndoRedoShortcuts();
	void ProcessSelectionShortcuts();

	void OnSceneLoad(const SceneLoadEvent& event);
	void OnPrefabEdit(const PrefabEditEvent& event);

	void DrawLightGizmos(Stage& stage, const std::vector<EntityID>& selectedEntities, Mango::DebugRenderer* debugRenderer);
	void DrawCameraGizmos(Stage& stage, const std::vector<EntityID>& selectedEntities, Mango::DebugRenderer* debugRenderer);

	static void GenerateVSCodeWorkspace();

	EventBus m_EventBus;
	AssetManager m_AssetManager;
	PanelManager m_PanelManager;
	ClipboardManager m_ClipboardManager;
	CommandHistory m_CommandHistory;
	Stage m_Stage;
	EditorCamera m_EditorCamera;
	ProjectSettings m_ProjectSettings;

	std::unique_ptr<TransformProcess> m_TransformProcess;
	std::unique_ptr<RenderProcess> m_RenderProcess;
	std::unique_ptr<AudioProcess> m_AudioProcess;
	std::unique_ptr<PhysicsProcess> m_PhysicsProcess;
	std::unique_ptr<GridRenderer> m_GridRenderer;
	std::unique_ptr<Framebuffer> m_ViewportFBO;
	std::unique_ptr<Framebuffer> m_GameFBO;
	std::unique_ptr<ScriptProcess> m_ScriptProcess;
	std::shared_ptr<Shader> m_MainShader;
	std::shared_ptr<Shader> m_SolidColorShader;
	std::shared_ptr<Shader> m_OutlineShader;
	std::shared_ptr<Shader> m_PickingShader;

	StageState m_currentStageState = StageState::Edit;

	Tool m_CurrentTool = Tool::Move;
	bool m_ShowGrid = true;
	float m_GridThickness = 1.0f;
	std::vector<EntityID> m_SelectedEntities;
	EntityID m_EntityPendingModelLoad = INVALID_ENTITY_ID;
	std::unordered_map<std::string, std::shared_ptr<Model>> m_ModelCache;

	float m_PhysicsAccumulator = 0.0f;
	bool m_ShowProjectSettings = false;

	bool m_AssetsPreloaded = false;
	bool m_IsLoadingAssets = false;
	int m_TotalAssetsToLoad = 0;
	int m_AssetsLoaded = 0;
	std::string m_CurrentAssetLoading = "";
	std::string m_CurrentPrefabEditingPath = "";
	std::string m_SelectedAssetPath = "";

	bool m_IsGameWindowFocused = false;

	struct AssetLoadingState {
		std::vector<std::string> assetsToLoad;
		size_t currentIndex = 0;
		bool isComplete = false;
		int assetsPerFrame = 1;
	} m_LoadingState;
};

#endif // !MANGOEDITOR_H