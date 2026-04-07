#include "HierarchyPanel.h"
#include "Core/Stage.h"
#include "Core/TransformProcess.h"
#include "Core/Shader.h"
#include "Core/AssetManager.h"
#include "Core/RenderModule.h"
#include "Core/RigidBodyModule.h"
#include "Core/ColliderModule.h"
#include "Core/Material.h"
#include "imgui.h"
#include <algorithm>

HierarchyPanel::HierarchyPanel(Stage& stage, std::vector<EntityID>& selectedEntities,
    std::shared_ptr<Shader> mainShader, AssetManager& assetManager, EntityID& entityPendingModelLoad)
    : m_stage(stage), m_selectedEntities(selectedEntities),
    m_mainShader(mainShader), m_assetManager(assetManager), m_entityPendingModelLoad(entityPendingModelLoad) {
}

void HierarchyPanel::Draw() {
    ImGui::Begin(GetPanelName());
    {
        if (ImGui::Button("Add Entity", ImVec2(ImGui::GetContentRegionAvail().x, 0.0f))) {
            m_stage.CreateEntity();
        }
        ImGui::Separator();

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
            for (EntityID id : m_selectedEntities) {
                m_stage.DeleteEntity(id);
            }
            m_selectedEntities.clear();
        }

        // ==========================================
        // RIGHT CLICK CONTEXT MENU
        // ==========================================
        if (ImGui::BeginPopupContextWindow("HierarchyContextWindow", ImGuiPopupFlags_MouseButtonRight | ImGuiPopupFlags_NoOpenOverItems)) {

            if (ImGui::MenuItem("Create Empty")) {
                EntityID newEntity = m_stage.CreateEntity()->GetId();
                m_selectedEntities.clear();
                m_selectedEntities.push_back(newEntity);
            }

            ImGui::Separator();

            if (ImGui::BeginMenu("3D Object")) {
                if (ImGui::MenuItem("Cube"))    CreatePrimitive("Cube");
                if (ImGui::MenuItem("Sphere"))  CreatePrimitive("Sphere");
                if (ImGui::MenuItem("Capsule")) CreatePrimitive("Capsule");
                if (ImGui::MenuItem("Cone"))    CreatePrimitive("Cone");
                ImGui::EndMenu();
            }

            ImGui::EndPopup();
        }
    }
    ImGui::End();

    // Handle deferred entity deletion
    if (m_entityToDelete != INVALID_ENTITY_ID) {
        m_stage.DeleteEntity(m_entityToDelete);
        m_selectedEntities.erase(
            std::remove(m_selectedEntities.begin(), m_selectedEntities.end(), m_entityToDelete),
            m_selectedEntities.end()
        );
        m_entityToDelete = INVALID_ENTITY_ID;
    }
}

void HierarchyPanel::CreatePrimitive(const std::string& type) {
    // 1. Create the Entity
    EntityID newEntityID = m_stage.CreateEntity()->GetId();
    Entity* entity = m_stage.GetEntity(newEntityID);
    entity->SetName(type);

    // 2. Setup the Render Module & Material
    auto& renderModule = entity->AddModule<RenderModule>();
    renderModule.material = std::make_shared<Material>();
    renderModule.material->shader = m_mainShader;
    renderModule.material->data.albedoColor = glm::vec4(1.0f, 1.0f, 1.0f, 1.0f);

    // 3. Load the 3D Model
    std::string modelName = type;
    std::transform(modelName.begin(), modelName.end(), modelName.begin(), ::tolower);
    std::string assetPath = "resources/models/" + modelName + ".glb"; // Note: change to .glb if you use glb!

    m_entityPendingModelLoad = newEntityID;
    m_assetManager.loadAssetAsync(assetPath);

    // 4. Setup Physics
    auto& rb = entity->AddModule<RigidBodyModule>();
    rb.motionType = MotionType::Dynamic;

    if (type == "Cube") {
        entity->AddModule<BoxColliderModule>();
    }
    else if (type == "Sphere") {
        auto& sphereCollider = entity->AddModule<SphereColliderModule>();
        sphereCollider.radius = 1.0f;

    }
    else if (type == "Capsule") {
        auto& capsuleCollider = entity->AddModule<CapsuleColliderModule>();
        capsuleCollider.halfHeight = 0.375f;
        capsuleCollider.radius = 0.375f;
    }
    else if (type == "Cone") {
        // Fallback: We don't have a ConeColliderModule yet, so use a Box for now
        entity->AddModule<BoxColliderModule>();
    }

    // 5. Auto-select the new object in the Editor
    m_selectedEntities.clear();
    m_selectedEntities.push_back(newEntityID);
}

// ... Keep your existing drawEntityNode function down here exactly as it is ...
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
                m_entityToDelete = entityId;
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