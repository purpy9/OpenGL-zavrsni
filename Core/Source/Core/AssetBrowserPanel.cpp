#include "AssetBrowserPanel.h"
#include "MaterialLoader.h"
#include "AssetManager.h"
#include "EventBus.h"
#include "Core/FileDialog.h"
#include "imgui.h"
#include <algorithm>
#include <iostream>

AssetBrowserPanel::AssetBrowserPanel(AssetManager& assetManager, EventBus& eventBus)
	: mAssetManager(assetManager), mEventBus(eventBus) {
}

void AssetBrowserPanel::Draw() {
	ImGui::Begin(GetPanelName());
	{
		renderToolbar();
		ImGui::Separator();
		renderSearchBar();
		ImGui::Separator();

		ImGui::BeginChild("AssetList", ImVec2(0, -50), true);
		renderAssetList();
		ImGui::EndChild();

		renderFooter();
	}
	ImGui::End();
}

void AssetBrowserPanel::renderToolbar() {
	if (mState.currentDirectory != "assets") {
		if (ImGui::Button("< Back")) {
			fs::path current(mState.currentDirectory);
			mState.currentDirectory = current.parent_path().string();
		}
		ImGui::SameLine();
	}

	if (ImGui::Button("Import Asset")) {
		std::string selectedPath;
		if (FileDialog::getPath(selectedPath)) {
			try {
				fs::path source(selectedPath);
				fs::path target = fs::path(mState.currentDirectory) / source.filename();

				if (!fs::exists(target)) {
					fs::create_directories(mState.currentDirectory);
					fs::copy_file(source, target, fs::copy_options::overwrite_existing);
					std::cout << "Imported asset: " << target << std::endl;
				}
			}
			catch (const fs::filesystem_error& e) {
				std::cerr << "Failed to copy file: " << e.what() << std::endl;
			}
		}
	}
	ImGui::SameLine();

	ImGui::Text("Path: %s", mState.currentDirectory.c_str());
	ImGui::SameLine(ImGui::GetContentRegionAvail().x - 100);

	if (ImGui::Button(mState.viewMode == BrowserState::ViewMode::Grid ? "Grid" : "List")) {
		mState.viewMode = mState.viewMode == BrowserState::ViewMode::Grid
			? BrowserState::ViewMode::List
			: BrowserState::ViewMode::Grid;
	}
}

void AssetBrowserPanel::renderSearchBar() {
	ImGui::SetNextItemWidth(-1);
	char searchBuffer[256];
	strncpy(searchBuffer, mState.searchFilter.c_str(), sizeof(searchBuffer) - 1);
	if (ImGui::InputTextWithHint("##Search", "Search assets...", searchBuffer, sizeof(searchBuffer))) {
		mState.searchFilter = searchBuffer;
	}
}

void AssetBrowserPanel::renderAssetList() {
	if (!fs::exists(mState.currentDirectory)) {
		ImGui::TextWrapped("Directory '%s' does not exist.", mState.currentDirectory.c_str());
		if (ImGui::Button("Create Directory")) {
			fs::create_directories(mState.currentDirectory);
		}
		return;
	}

	std::vector<fs::path> entries;
	for (const auto& entry : fs::directory_iterator(mState.currentDirectory)) {
		std::string filename = entry.path().filename().string();

		if (!mState.searchFilter.empty()) {
			std::string lowerFilename = filename;
			std::string lowerFilter = mState.searchFilter;
			std::transform(lowerFilename.begin(), lowerFilename.end(), lowerFilename.begin(), ::tolower);
			std::transform(lowerFilter.begin(), lowerFilter.end(), lowerFilter.begin(), ::tolower);

			if (lowerFilename.find(lowerFilter) == std::string::npos) {
				continue;
			}
		}
		entries.push_back(entry.path());
	}

	std::sort(entries.begin(), entries.end(), [](const fs::path& a, const fs::path& b) {
		bool aIsDir = fs::is_directory(a);
		bool bIsDir = fs::is_directory(b);
		if (aIsDir != bIsDir) return aIsDir;
		return a.filename().string() < b.filename().string();
		});

	if (mState.viewMode == BrowserState::ViewMode::Grid) {
		float thumbnailSize = mState.thumbnailSize;
		float panelWidth = ImGui::GetContentRegionAvail().x;
		int columnCount = std::max(1, (int)(panelWidth / (thumbnailSize + 10)));

		for (size_t i = 0; i < entries.size(); ++i) {
			renderAssetItemGrid(entries[i], thumbnailSize);
			if ((i + 1) % columnCount != 0 && i < entries.size() - 1) {
				ImGui::SameLine();
			}
		}
	}
	else {
		for (const auto& entry : entries) {
			renderAssetItemList(entry);
		}
	}

	if (entries.empty()) {
		ImGui::TextDisabled("No assets found");
	}
}

void AssetBrowserPanel::renderAssetItemGrid(const fs::path& path, float thumbnailSize) {
	std::string filename = path.filename().string();
	bool isDirectory = fs::is_directory(path);

	ImGui::BeginGroup();
	{
		ImVec2 cursorPos = ImGui::GetCursorScreenPos();
		ImDrawList* drawList = ImGui::GetWindowDrawList();

		ImVec4 bgColor = ImVec4(0.2f, 0.2f, 0.2f, 1.0f);
		if (mState.selectedAssetPath == path.string()) {
			bgColor = ImVec4(1.0f, 0.6f, 0.22f, 0.3f);
		}

		drawList->AddRectFilled(
			cursorPos,
			ImVec2(cursorPos.x + thumbnailSize, cursorPos.y + thumbnailSize),
			ImGui::ColorConvertFloat4ToU32(bgColor),
			4.0f
		);

		ImVec2 iconPos = ImVec2(cursorPos.x + 15, cursorPos.y + 15);
		ImVec2 iconSize = ImVec2(thumbnailSize - 30, thumbnailSize - 30);

		ImVec4 iconColor;
		const char* iconText;

		if (isDirectory) {
			iconColor = ImVec4(1.0f, 0.8f, 0.3f, 1.0f);
			iconText = "DIR";
		}
		else {
			std::string ext = getFileExtension(path.string());
			std::string type = getAssetTypeFromExtension(ext);
			iconColor = getAssetTypeColor(type);

			if (type == "Model") iconText = "3D";
			else if (type == "Texture") iconText = "IMG";
			else if (type == "Sound") iconText = "SND";
			else if (type == "Material") iconText = "MAT";
			else iconText = "?";
		}

		drawList->AddRectFilled(iconPos,
			ImVec2(iconPos.x + iconSize.x, iconPos.y + iconSize.y),
			ImGui::ColorConvertFloat4ToU32(iconColor),
			4.0f);

		ImVec2 textSize = ImGui::CalcTextSize(iconText);
		ImVec2 textPos = ImVec2(
			iconPos.x + (iconSize.x - textSize.x) * 0.5f,
			iconPos.y + (iconSize.y - textSize.y) * 0.5f
		);
		drawList->AddText(textPos, IM_COL32(255, 255, 255, 255), iconText);

		ImGui::SetCursorScreenPos(ImVec2(cursorPos.x, cursorPos.y));
		ImGui::InvisibleButton(filename.c_str(), ImVec2(thumbnailSize, thumbnailSize));

		if (ImGui::IsItemHovered()) {
			ImGui::SetTooltip("%s", path.string().c_str());
		}

		if (ImGui::IsItemClicked()) {
			if (isDirectory) {
				mState.currentDirectory = path.string();
			}
			else {
				mState.selectedAssetPath = path.string();
			}
		}

		if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(0) && !isDirectory) {
			mAssetManager.loadAsset(path.string());
		}

		// DRAG-DROP SOURCE
		if (ImGui::BeginDragDropSource() && !isDirectory) {
			std::string pathStr = path.string();
			std::string ext = getFileExtension(pathStr);
			std::string type = getAssetTypeFromExtension(ext);

			// Set payload type based on asset type
			const char* payloadType = "ASSET_BROWSER_ITEM";
			if (type == "Material") {
				payloadType = "MATERIAL_ASSET";
			}
			else if (type == "Texture") {
				payloadType = "TEXTURE_ASSET";
			}
			else if (type == "Model") {
				payloadType = "MODEL_ASSET";
			}

			ImGui::SetDragDropPayload(payloadType, pathStr.c_str(), pathStr.size() + 1);
			ImGui::Text("%s", filename.c_str());
			ImGui::EndDragDropSource();
		}

		ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + thumbnailSize);
		ImGui::TextWrapped("%s", filename.c_str());
		ImGui::PopTextWrapPos();
	}
	ImGui::EndGroup();
}

void AssetBrowserPanel::renderAssetItemList(const fs::path& path) {
	std::string filename = path.filename().string();
	bool isDirectory = fs::is_directory(path);

	ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_Leaf |
		ImGuiTreeNodeFlags_NoTreePushOnOpen |
		ImGuiTreeNodeFlags_SpanFullWidth;

	if (mState.selectedAssetPath == path.string()) {
		flags |= ImGuiTreeNodeFlags_Selected;
	}

	ImVec4 iconColor;
	if (isDirectory) {
		iconColor = ImVec4(1.0f, 0.8f, 0.3f, 1.0f);
	}
	else {
		std::string ext = getFileExtension(path.string());
		std::string type = getAssetTypeFromExtension(ext);
		iconColor = getAssetTypeColor(type);
	}

	ImGui::PushStyleColor(ImGuiCol_Text, iconColor);
	ImGui::Text(isDirectory ? "[D]" : "[F]");
	ImGui::PopStyleColor();
	ImGui::SameLine();

	bool clicked = ImGui::TreeNodeEx(filename.c_str(), flags);

	if (ImGui::IsItemClicked()) {
		if (isDirectory) {
			mState.currentDirectory = path.string();
		}
		else {
			mState.selectedAssetPath = path.string();
		}
	}

	if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(0) && !isDirectory) {
		mAssetManager.loadAsset(path.string());
	}

	// DRAG-DROP SOURCE for list view
	if (ImGui::BeginDragDropSource() && !isDirectory) {
		std::string pathStr = path.string();
		std::string ext = getFileExtension(pathStr);
		std::string type = getAssetTypeFromExtension(ext);

		const char* payloadType = "ASSET_BROWSER_ITEM";
		if (type == "Material") {
			payloadType = "MATERIAL_ASSET";
		}
		else if (type == "Texture") {
			payloadType = "TEXTURE_ASSET";
		}
		else if (type == "Model") {
			payloadType = "MODEL_ASSET";
		}

		ImGui::SetDragDropPayload(payloadType, pathStr.c_str(), pathStr.size() + 1);
		ImGui::Text("%s", filename.c_str());
		ImGui::EndDragDropSource();
	}

	if (!isDirectory) {
		ImGui::SameLine(300);
		std::string ext = getFileExtension(path.string());
		std::string type = getAssetTypeFromExtension(ext);
		ImGui::TextDisabled("%s", type.c_str());
	}
}

void AssetBrowserPanel::renderFooter() {
	if (!mState.selectedAssetPath.empty()) {
		ImGui::Separator();
		fs::path selectedPath(mState.selectedAssetPath);
		std::string filename = selectedPath.filename().string();
		std::string ext = getFileExtension(mState.selectedAssetPath);
		std::string type = getAssetTypeFromExtension(ext);

		std::string displayName = filename;
		if (filename.size() > 10)
			displayName = filename.substr(0, 10) + "...";

		ImGui::Text("Selected: %s", displayName.c_str());
		ImGui::SameLine();
		ImGui::TextColored(getAssetTypeColor(type), "[%s]", type.c_str());

		ImGui::SameLine();
		if (ImGui::Button("Load")) {
			mAssetManager.loadAsset(mState.selectedAssetPath);
		}

		ImGui::SameLine();
		if (ImGui::Button("Delete")) {
			try {
				fs::remove(mState.selectedAssetPath);
				mState.selectedAssetPath.clear();
			}
			catch (const fs::filesystem_error& e) {
				std::cerr << "Failed to delete file: " << e.what() << std::endl;
			}
		}
	}
}

std::string AssetBrowserPanel::getFileExtension(const std::string& path) const {
	size_t dotPos = path.find_last_of('.');
	if (dotPos != std::string::npos) {
		std::string ext = path.substr(dotPos + 1);
		std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
		return ext;
	}
	return "";
}

std::string AssetBrowserPanel::getAssetTypeFromExtension(const std::string& ext) const {
	static const std::vector<std::string> modelExts = { "gltf", "glb", "obj", "fbx" };
	static const std::vector<std::string> textureExts = { "png", "jpg", "jpeg", "bmp", "tga" };
	static const std::vector<std::string> soundExts = { "wav", "mp3", "ogg" };
	static const std::vector<std::string> materialExts = { "mat", "material", "json" };

	if (std::find(modelExts.begin(), modelExts.end(), ext) != modelExts.end()) {
		return "Model";
	}
	if (std::find(textureExts.begin(), textureExts.end(), ext) != textureExts.end()) {
		return "Texture";
	}
	if (std::find(soundExts.begin(), soundExts.end(), ext) != soundExts.end()) {
		return "Sound";
	}
	if (std::find(materialExts.begin(), materialExts.end(), ext) != materialExts.end()) {
		return "Material";
	}
	return "Unknown";
}

ImVec4 AssetBrowserPanel::getAssetTypeColor(const std::string& type) const {
	if (type == "Model") return ImVec4(0.4f, 0.7f, 1.0f, 1.0f);
	if (type == "Texture") return ImVec4(1.0f, 0.6f, 0.22f, 1.0f);
	if (type == "Sound") return ImVec4(0.5f, 1.0f, 0.5f, 1.0f);
	if (type == "Material") return ImVec4(0.9f, 0.3f, 0.9f, 1.0f);
	return ImVec4(0.7f, 0.7f, 0.7f, 1.0f);
}