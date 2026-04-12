#include "AssetBrowserPanel.h"
#include "AssetManager.h"
#include "MaterialLoader.h"
#include "imgui.h"

#include "..//Editor/FileDialog.h"
#include "../Engine/EventBus.h"
#include "../Engine/Logger.h"

#include <algorithm>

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
                fs::copy_file(source, target, fs::copy_options::overwrite_existing);
                mAssetManager.loadAssetAsync(target.string());
            }
            catch (const fs::filesystem_error& e) {
                MANGO_CORE_ERROR << "Failed to import asset: " << e.what() << "\n";
            }
        }
    }
}

void AssetBrowserPanel::renderSearchBar() {
    ImGui::Text("Search:");
    ImGui::SameLine();
    char buffer[256];
    strncpy(buffer, mState.searchFilter.c_str(), sizeof(buffer) - 1);
    if (ImGui::InputText("##Search", buffer, sizeof(buffer))) {
        mState.searchFilter = buffer;
    }
}

void AssetBrowserPanel::renderAssetList() {
    if (!fs::exists(mState.currentDirectory)) return;

    float padding = 16.0f;
    float cellSize = mState.thumbnailSize + padding;
    float panelWidth = ImGui::GetContentRegionAvail().x;
    int columnCount = std::max(1, (int)(panelWidth / cellSize));

    ImGui::Columns(columnCount, 0, false);

    for (const auto& entry : fs::directory_iterator(mState.currentDirectory)) {
        std::string filename = entry.path().filename().string();

        // Apply search filter
        if (!mState.searchFilter.empty()) {
            std::string lowerFilename = filename;
            std::string lowerFilter = mState.searchFilter;
            std::transform(lowerFilename.begin(), lowerFilename.end(), lowerFilename.begin(), ::tolower);
            std::transform(lowerFilter.begin(), lowerFilter.end(), lowerFilter.begin(), ::tolower);
            if (lowerFilename.find(lowerFilter) == std::string::npos) continue;
        }

        ImGui::PushID(filename.c_str());

        // Draw Folder vs File logic
        if (entry.is_directory()) {
            if (ImGui::Button(filename.c_str(), ImVec2(mState.thumbnailSize, mState.thumbnailSize))) {
                mState.currentDirectory = entry.path().string();
            }
        }
        else {
            ImGui::Button(filename.c_str(), ImVec2(mState.thumbnailSize, mState.thumbnailSize));

            // ==========================================
            // GLOBALLY FIXED DRAG AND DROP SOURCE
            // ==========================================
            if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceAllowNullID)) {
                std::string itemPath = entry.path().string();
                std::replace(itemPath.begin(), itemPath.end(), '\\', '/'); // Standardize slashes

                std::string ext = getAssetTypeFromExtension(entry.path().extension().string());

                // The + 1 is absolutely mandatory to send the '\0' null terminator over the payload!
                if (ext == "Sound") {
                    ImGui::SetDragDropPayload("SOUND_ASSET", itemPath.c_str(), itemPath.size() + 1);
                }
                else if (ext == "Texture") {
                    ImGui::SetDragDropPayload("TEXTURE_ASSET", itemPath.c_str(), itemPath.size() + 1);
                }
                else if (ext == "Model") {
                    ImGui::SetDragDropPayload("MODEL_ASSET", itemPath.c_str(), itemPath.size() + 1);
                }
                else if (ext == "Material") {
                    ImGui::SetDragDropPayload("MATERIAL_ASSET", itemPath.c_str(), itemPath.size() + 1);
                }

                ImGui::Text("Moving %s", filename.c_str());
                ImGui::EndDragDropSource();
            }
        }

        // Handle double-clicking to select
        if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
            mState.selectedAssetPath = entry.path().string();
        }

        ImGui::TextWrapped("%s", filename.c_str());
        ImGui::NextColumn();
        ImGui::PopID();
    }
    ImGui::Columns(1);
}

void AssetBrowserPanel::renderFooter() {
    ImGui::Text("Current Path: %s", mState.currentDirectory.c_str());
    ImGui::SameLine(ImGui::GetWindowWidth() - 200);
    ImGui::SliderFloat("Icon Size", &mState.thumbnailSize, 32.0f, 128.0f);
}

std::string AssetBrowserPanel::getAssetTypeFromExtension(const std::string& extRaw) const {
    std::string ext = extRaw;
    if (!ext.empty() && ext[0] == '.') ext = ext.substr(1);
    std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);

    static const std::vector<std::string> modelExts = { "gltf", "glb", "obj", "fbx" };
    static const std::vector<std::string> textureExts = { "png", "jpg", "jpeg", "bmp", "tga" };
    static const std::vector<std::string> soundExts = { "wav", "mp3", "ogg" };
    static const std::vector<std::string> materialExts = { "mat", "material", "json" };

    if (std::find(modelExts.begin(), modelExts.end(), ext) != modelExts.end()) return "Model";
    if (std::find(textureExts.begin(), textureExts.end(), ext) != textureExts.end()) return "Texture";
    if (std::find(soundExts.begin(), soundExts.end(), ext) != soundExts.end()) return "Sound";
    if (std::find(materialExts.begin(), materialExts.end(), ext) != materialExts.end()) return "Material";

    return "";
}