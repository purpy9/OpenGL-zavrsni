#include "HierarchyPanel.h"
#include "imgui.h"

#include "../Assets/AssetManager.h"
#include "../Assets/PrefabSerializer.h"
#include "../Commands/CreateEntityCommand.h"
#include "../Commands/DeleteEntityCommand.h"
#include "../ECS/Stage.h"
#include "../ECS/RenderModule.h"
#include "../ECS/RigidBodyModule.h"
#include "../ECS/ColliderModule.h"
#include "../System/TransformProcess.h"
#include "../Graphics/Material.h"
#include "../Graphics/Shader.h"

#include <algorithm>
#include <filesystem>

HierarchyPanel::HierarchyPanel(Stage& stage, std::vector<EntityID>& selectedEntities,
    std::shared_ptr<Shader> mainShader, AssetManager& assetManager, EntityID& entityPendingModelLoad,
    CommandHistory& commandHistory)
    : m_stage(stage), m_selectedEntities(selectedEntities),
    m_mainShader(mainShader), m_assetManager(assetManager), m_entityPendingModelLoad(entityPendingModelLoad),
    m_commandHistory(commandHistory) {}

void HierarchyPanel::Draw() {
    ImGui::Begin(GetPanelName());
    {
        ImGui::Separator();

        // ==========================================
        // NEW: GLOBAL F2 RENAME SHORTCUT
        // ==========================================
        if (!ImGui::GetIO().WantTextInput && ImGui::IsKeyPressed(ImGuiKey_F2, false)) {
            // Only trigger if exactly ONE entity is selected
            if (m_selectedEntities.size() == 1) {
                EntityID selectedId = m_selectedEntities[0];
                Entity* entity = m_stage.GetEntity(selectedId);

                if (entity) {
                    m_renameState.entityId = selectedId;
                    m_renameState.isActive = true;
                    m_renameState.focusRequested = true;
                    strncpy(m_renameState.buffer, entity->GetName().c_str(), sizeof(m_renameState.buffer) - 1);
                    m_renameState.buffer[sizeof(m_renameState.buffer) - 1] = '\0';
                }
            }
        }
        // ==========================================

        auto rootEntitiesCopy = m_stage.GetRootEntities();
        for (EntityID id : rootEntitiesCopy) {
            drawEntityNode(id);
        }

        // Empty space for dropping entities to make them root
        ImVec2 regionAvail = ImGui::GetContentRegionAvail();
        ImGui::Dummy(regionAvail);

        if (ImGui::BeginDragDropTarget()) {
            if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("HIERARCHY_ENTITY")) {
                EntityID childId = *(const EntityID*)payload->Data;
                m_stage.SetParent(childId, INVALID_ENTITY_ID);
            }
            ImGui::EndDragDropTarget();
        }

        // Delete key handling
        if (ImGui::IsKeyPressed(ImGuiKey_Delete) && !m_selectedEntities.empty() && !ImGui::GetIO().WantTextInput) {
            auto entitiesToDelete = m_selectedEntities;
            for (EntityID id : entitiesToDelete) {
                // Use 'id' here, NOT 'entityId'
                m_commandHistory.ExecuteCommand(std::make_unique<DeleteEntityCommand>(
                    m_stage, m_assetManager, m_selectedEntities, m_entityPendingModelLoad, id
                ));
            }
        }

        // ==========================================
        // RIGHT CLICK CONTEXT MENU (SMART FOLDERS)
        // ==========================================
        if (ImGui::BeginPopupContextWindow("HierarchyContextWindow", ImGuiPopupFlags_MouseButtonRight | ImGuiPopupFlags_NoOpenOverItems)) {

            if (ImGui::MenuItem("Create Empty")) {
                Entity* newEnt = m_stage.CreateEntity();
                m_commandHistory.ExecuteCommand(std::make_unique<CreateEntityCommand>(
                    m_stage, m_assetManager, m_selectedEntities, newEnt->GetId()
                ));
            }

            ImGui::Separator();

            // Check if the base prefab folder exists
            if (std::filesystem::exists("resources/prefabs")) {

                // Iterate through everything inside resources/prefabs/
                for (const auto& entry : std::filesystem::directory_iterator("resources/prefabs")) {

                    // IF IT IS A FOLDER: Create a Sub-Menu!
                    if (entry.is_directory()) {
                        std::string folderName = entry.path().filename().string();

                        if (ImGui::BeginMenu(folderName.c_str())) {
                            // Look inside this folder for prefabs
                            for (const auto& subEntry : std::filesystem::directory_iterator(entry.path())) {
                                if (subEntry.is_regular_file() && subEntry.path().extension() == ".prefab") {
                                    std::string prefabName = subEntry.path().stem().string();

                                    if (ImGui::MenuItem(prefabName.c_str())) {
                                        EntityID spawnedObject = PrefabSerializer::Load(m_stage, m_assetManager,
                                            subEntry.path().generic_string(), m_entityPendingModelLoad);

                                        if (spawnedObject != INVALID_ENTITY_ID) {
                                            m_selectedEntities.clear();
                                            m_selectedEntities.push_back(spawnedObject);
                                        }
                                    }
                                }
                            }
                            ImGui::EndMenu();
                        }
                    }
                    // IF IT IS A LOOSE FILE in the root directory: Just make a normal button
                    else if (entry.is_regular_file() && entry.path().extension() == ".prefab") {
                        std::string prefabName = entry.path().stem().string();

                        if (ImGui::MenuItem(prefabName.c_str())) {
                            EntityID spawnedObject = PrefabSerializer::Load(
                                m_stage, m_assetManager, entry.path().generic_string(), m_entityPendingModelLoad
                            );

                            if (spawnedObject != INVALID_ENTITY_ID) {
                                m_selectedEntities.clear();
                                m_selectedEntities.push_back(spawnedObject);
                            }
                        }
                    }
                }
            }
            else {
                ImGui::MenuItem("resources/prefabs/ folder missing", nullptr, false, false);
            }

            ImGui::EndPopup();
        }
    }
    ImGui::End();
}

void HierarchyPanel::drawEntityNode(EntityID entityId) {
    Entity* entity = m_stage.GetEntity(entityId);
    if (!entity) return;

    auto transformModule = entity->GetModule<TransformModule>();

    ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth;

    bool isSelected = (std::find(m_selectedEntities.begin(), m_selectedEntities.end(), entityId) != m_selectedEntities.end());

    if (isSelected) {
        flags |= ImGuiTreeNodeFlags_Selected;
    }

    bool isLeaf = transformModule->Children.empty();

    if (isLeaf) {
        flags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen;
    }

    // Handle renaming
    bool isRenaming = (m_renameState.isActive && m_renameState.entityId == entityId);

    if (isRenaming) {
        if (m_renameState.focusRequested) {
            ImGui::SetKeyboardFocusHere();
            m_renameState.focusRequested = false;
        }

        ImGui::PushItemWidth(-1);
        if (ImGui::InputText("##rename", m_renameState.buffer, sizeof(m_renameState.buffer),
            ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll)) {
            entity->SetName(std::string(m_renameState.buffer));
            m_renameState.isActive = false;
        }
        ImGui::PopItemWidth();

        // Cancel renaming on Escape
        if (ImGui::IsKeyPressed(ImGuiKey_Escape)) {
            m_renameState.isActive = false;
        }

        // Cancel renaming if clicked outside
        if (!ImGui::IsItemActive() && ImGui::IsMouseClicked(0)) {
            m_renameState.isActive = false;
        }
    }
    else {
        // Normal tree node display
        bool isOpen = ImGui::TreeNodeEx((void*)(uint64_t)entityId, flags, entity->GetName().c_str());

        // Handle single click selection
        if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen()) {
            if (!ImGui::GetIO().KeyCtrl) {
                m_selectedEntities.clear();
            }

            if (isSelected) {
                m_selectedEntities.erase(std::remove(m_selectedEntities.begin(), m_selectedEntities.end(), entityId),
                    m_selectedEntities.end());
            }
            else {
                m_selectedEntities.push_back(entityId);
            }
        }

        // Handle double click for renaming
        if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(0)) {
            m_renameState.entityId = entityId;
            m_renameState.isActive = true;
            m_renameState.focusRequested = true;
            strncpy(m_renameState.buffer, entity->GetName().c_str(), sizeof(m_renameState.buffer) - 1);
            m_renameState.buffer[sizeof(m_renameState.buffer) - 1] = '\0';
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
                m_stage.SetParent(childId, entityId);
            }
            ImGui::EndDragDropTarget();
        }

        // Context menu
        if (ImGui::BeginPopupContextItem()) {
            if (ImGui::MenuItem("Rename")) {
                m_renameState.entityId = entityId;
                m_renameState.isActive = true;
                m_renameState.focusRequested = true;
                strncpy(m_renameState.buffer, entity->GetName().c_str(), sizeof(m_renameState.buffer) - 1);
                m_renameState.buffer[sizeof(m_renameState.buffer) - 1] = '\0';
            }
            if (ImGui::MenuItem("Delete Entity")) {
                m_commandHistory.ExecuteCommand(std::make_unique<DeleteEntityCommand>(
                    m_stage, m_assetManager, m_selectedEntities, m_entityPendingModelLoad, entityId
                ));
            }

            ImGui::Separator();

            // ==========================================
            // NEW: SAVE PREFAB BUTTON
            // ==========================================
            if (ImGui::MenuItem("Save as Prefab")) {
                // 1. Ensure the folder actually exists on the hard drive
                std::filesystem::create_directories("assets/prefabs");

                // 2. Call our Glaze Serializer!
                PrefabSerializer::Save(entity, "assets/prefabs/" + entity->GetName() + ".prefab");
            }

            ImGui::EndPopup();
        }

        // Draw children if node is open
        if (isOpen && !isLeaf) {
            auto childrenCopy = transformModule->Children;
            for (EntityID childId : childrenCopy) {
                drawEntityNode(childId);
            }
            ImGui::TreePop();
        }
    }
}