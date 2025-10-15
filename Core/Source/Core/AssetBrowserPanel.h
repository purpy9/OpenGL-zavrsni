#ifndef ASSETBROWSERPANEL_H
#define ASSETBROWSERPANEL_H

#include <string>
#include <filesystem>
#include <vector>
#include "imgui.h"

namespace fs = std::filesystem;

class AssetManager;
class EventBus;

class AssetBrowserPanel {
public:
	AssetBrowserPanel(AssetManager& assetManager, EventBus& eventBus);
	~AssetBrowserPanel() = default;

	void Draw();
	const char* GetPanelName() const { return "Asset Browser"; }

private:
	struct BrowserState {
		std::string currentDirectory = "assets";
		std::string selectedAssetPath;

		enum class ViewMode { Grid, List } viewMode = ViewMode::Grid;

		float thumbnailSize = 80.0f;
		std::string searchFilter;
	} mState;

	AssetManager& mAssetManager;
	EventBus& mEventBus;

	// Rendering methods
	void renderToolbar();
	void renderSearchBar();
	void renderAssetList();
	void renderAssetItemGrid(const fs::path& path, float thumbnailSize);
	void renderAssetItemList(const fs::path& path);
	void renderFooter();

	// Helper methods
	std::string getFileExtension(const std::string& path) const;
	std::string getAssetTypeFromExtension(const std::string& ext) const;
	ImVec4 getAssetTypeColor(const std::string& type) const;
};

#endif