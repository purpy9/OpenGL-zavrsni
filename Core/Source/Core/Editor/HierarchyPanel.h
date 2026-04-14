#ifndef HIERARCHYPANEL_H
#define HIERARCHYPANEL_H

#include "Panel.h"

#include "../Commands/CommandHistory.h"
#include "../Engine/Types.h"

#include <vector>
#include <cstring>
#include <memory>

class Stage;
class Shader;
class AssetManager;

class HierarchyPanel : public Panel {
public:
    HierarchyPanel(Stage& stage, std::vector<EntityID>& selectedEntities,
        std::shared_ptr<Shader> mainShader, AssetManager& assetManager,
        EntityID& entityPendingModelLoad, CommandHistory& commandHistory);
    ~HierarchyPanel() = default;

    void Draw() override;
    const char* GetPanelName() const override { return "Hierarchy"; }

private:
    Stage& m_stage;
    std::vector<EntityID>& m_selectedEntities;
    std::shared_ptr<Shader> m_mainShader;
    AssetManager& m_assetManager;
    EntityID& m_entityPendingModelLoad;
    CommandHistory& m_commandHistory;

    // Rename state
    struct RenameBuffer {
        EntityID entityId = INVALID_ENTITY_ID;
        char buffer[128] = "";
        bool isActive = false;
        bool focusRequested = false;
    } m_renameState;

    EntityID m_entityToDelete = INVALID_ENTITY_ID;

    std::vector<EntityID> m_visibleNodes;
    EntityID m_lastInteractedEntity = INVALID_ENTITY_ID;

    // Helper methods
    void drawEntityNode(EntityID entityId);
};

#endif // HIERARCHYPANEL_H