#ifndef HIERARCHYPANEL_H
#define HIERARCHYPANEL_H

#include "Panel.h"
#include "Types.h"
#include <vector>
#include <cstring>

class Stage;

class HierarchyPanel : public Panel {
public:
    HierarchyPanel(Stage& stage, std::vector<EntityID>& selectedEntities);
    ~HierarchyPanel() = default;

    void Draw() override;
    const char* GetPanelName() const override { return "Hierarchy"; }

private:
    Stage& m_stage;
    std::vector<EntityID>& m_selectedEntities;

    // Rename state
    struct RenameBuffer {
        EntityID entityId = INVALID_ENTITY_ID;
        char buffer[128] = "";
        bool isActive = false;
        bool focusRequested = false;
    } m_renameState;

    EntityID m_entityToDelete = INVALID_ENTITY_ID;

    // Helper methods
    void drawEntityNode(EntityID entityId);
};

#endif // HIERARCHYPANEL_H