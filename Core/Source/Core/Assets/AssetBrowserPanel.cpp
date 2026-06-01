#include "AssetBrowserPanel.h"
#include "AssetManager.h"
#include "AssetEvents.h"
#include "MaterialLoader.h"
#include "imgui.h"

#include "..//Editor/FileDialog.h"
#include "../Engine/EventBus.h"
#include "../Engine/Logger.h"

#include <algorithm>
#include <fstream>
#include <cstdlib>

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#endif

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
    static char searchBuf[256] = "";
    if (ImGui::InputText("##Search", searchBuf, sizeof(searchBuf)))
        mState.searchFilter = searchBuf;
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
            // 1. UNIFIED DRAG AND DROP SOURCE
            // ==========================================
            if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceAllowNullID)) {
                std::string itemPath = entry.path().string();
                std::replace(itemPath.begin(), itemPath.end(), '\\', '/'); // Standardize slashes
                std::string ext = getAssetTypeFromExtension(entry.path().extension().string());

                // Conditionally assign ONLY the correct payload!
                if (ext == "Sound") {
                    ImGui::SetDragDropPayload("SOUND_ASSET", itemPath.c_str(), itemPath.size() + 1);
                }
                else if (ext == "Texture") {
                    ImGui::SetDragDropPayload("TEXTURE_ASSET", itemPath.c_str(), itemPath.size() + 1);
                }
                else if (ext == "Material") {
                    ImGui::SetDragDropPayload("MATERIAL_ASSET", itemPath.c_str(), itemPath.size() + 1);
                }
                else if (ext == "Model") {
                    ImGui::SetDragDropPayload("MODEL_ASSET", itemPath.c_str(), itemPath.size() + 1);
                    // Models can ALSO be dropped in the hierarchy, so we add a secondary payload
                    ImGui::SetDragDropPayload("ASSET_BROWSER_ITEM", itemPath.c_str(), itemPath.size() + 1);
                }
                else if (ext == "Script") {
                    ImGui::SetDragDropPayload("SCRIPT_ASSET", itemPath.c_str(), itemPath.size() + 1);
                }
                else {
                    // Fallback for .prefab and .mango scenes
                    ImGui::SetDragDropPayload("ASSET_BROWSER_ITEM", itemPath.c_str(), itemPath.size() + 1);
                }

                ImGui::Text("Moving %s", filename.c_str());
                ImGui::EndDragDropSource();
            }

            // ==========================================
                        // 2. DOUBLE CLICK TO OPEN SCENES & PREFABS & SCRIPTS
                        // ==========================================
            if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                std::string ext = entry.path().extension().string();
                std::string standardizedPath = entry.path().string();
                std::replace(standardizedPath.begin(), standardizedPath.end(), '\\', '/');

                if (ext == ".mango") {
                    mEventBus.Publish(SceneLoadEvent{ standardizedPath });
                }
                else if (ext == ".prefab") {
                    mEventBus.Publish(PrefabEditEvent{ standardizedPath });
                }
                // ---> NEW: OPEN LUA SCRIPTS IN VS CODE <---
                else if (ext == ".lua") {
                    if (!IsVSCodeInstalled()) {
                        MANGO_CORE_ERROR << "Failed to open script: Visual Studio Code is not installed or 'code' is not in PATH.";
                        // Optional: You could also trigger an ImGui popup here alerting the user!
                    }
                    else {
                        MANGO_CORE_INFO << "Launching VS Code for: " << filename;

                #ifdef _WIN32
                        // Windows: ShellExecuteA completely bypasses cmd.exe for a silent launch
                        std::string params = "assets -g \"" + standardizedPath + "\"";
                        ShellExecuteA(NULL, "open", "code", params.c_str(), NULL, SW_HIDE);
                #else
                        // Linux/macOS: The '&' runs it in the background, suppressing terminal hangs
                        // '> /dev/null 2>&1' silences all stdout and stderr from leaking into your engine console
                        std::string command = "code assets -g \"" + standardizedPath + "\" > /dev/null 2>&1 &";
                        std::system(command.c_str());
                #endif // !_WIN32
                    }
                }
            }
            // ---> NEW: SINGLE CLICK TO SELECT ASSET <---
            else if (ImGui::IsItemHovered() && ImGui::IsMouseReleased(ImGuiMouseButton_Left)
                && ImGui::GetIO().MouseDragMaxDistanceSqr[0] < 15.0f) {
                std::string standardizedPath = entry.path().string();
                std::replace(standardizedPath.begin(), standardizedPath.end(), '\\', '/');

                mState.selectedAssetPath = standardizedPath;
                mEventBus.Publish(AssetSelectedEvent{ standardizedPath });
            }

            // ==========================================
            // 3. RIGHT CLICK CONTEXT MENU (Delete)
            // ==========================================
            if (ImGui::BeginPopupContextItem()) {
                if (ImGui::MenuItem("Delete Asset")) {
                    std::filesystem::remove(entry.path());
                }
                ImGui::EndPopup();
            }

            // ==========================================
            // 4. DELETE KEY SHORTCUT
            // ==========================================
            if (ImGui::IsItemHovered() && ImGui::IsKeyPressed(ImGuiKey_Delete, false)) {
                std::filesystem::remove(entry.path());
            }
        }

        // Draw the text label exactly ONCE per item
        ImGui::TextWrapped("%s", filename.c_str());

        ImGui::NextColumn();
        ImGui::PopID();
    }
    ImGui::Columns(1);

    // ==========================================
    // NEW: BACKGROUND RIGHT-CLICK MENU (Create Material)
    // ==========================================
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8, 8));
    if (ImGui::BeginPopupContextWindow("AssetBrowserContext", ImGuiPopupFlags_MouseButtonRight | ImGuiPopupFlags_NoOpenOverItems)) {
        if (ImGui::BeginMenu("Create")) {
            if (ImGui::MenuItem("Material")) {
                std::string newMatPath = "assets/New_Material.mat";

                // Prevent overwriting if "New_Material" already exists
                int copyNum = 1;
                while (std::filesystem::exists(newMatPath)) {
                    newMatPath = "assets/New_Material_" + std::to_string(copyNum) + ".mat";
                    copyNum++;
                }

                MaterialData defaultData;
                defaultData.name = "New Material";
                defaultData.albedoColor = glm::vec4(1.0f);

                MaterialLoader::saveMaterial(newMatPath, defaultData);
            }

            if (ImGui::MenuItem("Script")) {
                std::string newScriptPath = mState.currentDirectory + "/NewScript.lua";

                // Avoid overwriting an existing file
                int copyNum = 1;
                while (std::filesystem::exists(newScriptPath)) {
                    newScriptPath = mState.currentDirectory + "/NewScript_" + std::to_string(copyNum) + ".lua";
                    copyNum++;
                }

                // Write a default Lua template
                std::ofstream file(newScriptPath);
                if (file.is_open()) {
                    file << "-- " << std::filesystem::path(newScriptPath).filename().string() << "\n\n";
                    file << "function OnStart(entity)\n";
                    file << "    -- Called once when the scene starts\n";
                    file << "end\n\n";
                    file << "function OnUpdate(deltaTime, entity)\n";
                    file << "    -- Called every frame\n";
                    file << "end\n";
                    file.close();
                }
            }
            ImGui::EndMenu();
        }
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar();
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
    static const std::vector<std::string> scriptExts = { "lua" };

    if (std::find(modelExts.begin(), modelExts.end(), ext) != modelExts.end()) return "Model";
    if (std::find(textureExts.begin(), textureExts.end(), ext) != textureExts.end()) return "Texture";
    if (std::find(soundExts.begin(), soundExts.end(), ext) != soundExts.end()) return "Sound";
    if (std::find(materialExts.begin(), materialExts.end(), ext) != materialExts.end()) return "Material";
    if (std::find(scriptExts.begin(), scriptExts.end(), ext) != scriptExts.end()) return "Script";

    return "";
}

bool AssetBrowserPanel::IsVSCodeInstalled() {
    static int result = -1;
    if (result == -1) {
#ifdef _WIN32
        result = std::system("where code >nul 2>nul");
#else
        result = std::system("which code > /dev/null 2>&1");
#endif
    }
    return result == 0;
}