#ifndef PROPERTIESPANEL_H
#define PROPERTIESPANEL_H

#include "Panel.h"
#include "Types.h"
#include <vector>
#include <memory>

class Stage;
class Shader;
class AssetManager;
class Entity;

class PropertiesPanel : public Panel {
public:
    PropertiesPanel(Stage& stage,
        std::vector<EntityID>& selectedEntities,
        std::shared_ptr<Shader> mainShader,
        AssetManager& assetManager,
        EntityID& entityPendingModelLoad);
    ~PropertiesPanel() = default;

    void Draw() override;
    const char* GetPanelName() const override { return "Properties"; }

private:
    Stage& m_stage;
    std::vector<EntityID>& m_selectedEntities;
    std::shared_ptr<Shader> m_mainShader;
    AssetManager& m_assetManager;
    EntityID& m_entityPendingModelLoad;

    char m_entityNameBuffer[128] = "";
    EntityID m_lastSelectedEntity = INVALID_ENTITY_ID;

    // Helper methods
    void updateEntityNameBuffer(Entity* entity);
};

#endif // PROPERTIESPANEL_H