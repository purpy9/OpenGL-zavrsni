#ifndef PROPERTIESPANEL_H
#define PROPERTIESPANEL_H

#include "Panel.h"

#include "../Commands/CommandHistory.h"
#include "../Commands/TransformCommand.h"
#include "../ECS/LightModule.h"
#include "../Engine/Types.h"
#include "../Graphics/Texture.h"

#include <vector>
#include <memory>
#include <functional>
#include <string>
#include <filesystem>

namespace fs = std::filesystem;

class Stage;
class Shader;
class AssetManager;
class Entity;
class RenderModule;
class Texture;
class MaterialData;

class PropertiesPanel : public Panel {
public:
    PropertiesPanel(Stage& stage,
        std::vector<EntityID>& selectedEntities,
        std::string& selectedAssetPath,
        std::shared_ptr<Shader> mainShader,
        AssetManager& assetManager,
        EntityID& entityPendingModelLoad,
        CommandHistory& commandHistory);
    ~PropertiesPanel() = default;

    void Draw() override;
    const char* GetPanelName() const override { return "Properties"; }

private:
    Stage& m_stage;
    std::vector<EntityID>& m_selectedEntities;
    std::string& m_selectedAssetPath;
    std::shared_ptr<Shader> m_mainShader;
    AssetManager& m_assetManager;
    EntityID& m_entityPendingModelLoad;

    char m_entityNameBuffer[128] = "";
    EntityID m_lastSelectedEntity = INVALID_ENTITY_ID;
    size_t m_lastSelectedEntityCount = 0;

    glm::vec3 m_cachedEulerAngles = glm::vec3(0.0f);
    EntityID m_eulerCacheEntity = INVALID_ENTITY_ID;

    // Module registration system
    struct ModuleOption {
        std::string name;
        std::function<void(Entity*)> addFunction;
        std::function<bool(Entity*)> hasFunction;
        std::function<void(Entity*)> removeFunction;
        bool canRemove;
    };
    std::vector<ModuleOption> m_availableModules;

    CommandHistory& m_commandHistory;
    TransformCommand::TransformData m_dragInitialState;
    LightModule m_lightInitialState;

    // Helper methods
    void updateEntityNameBuffer(Entity* entity);
    void initializeModuleOptions();
    void drawAddModuleMenu(Entity* entity);
    void drawModuleHeader(Entity* entity, const std::string& moduleName, bool canRemove, std::function<void()> removeFunction);

    //Universal Asset Slot
    bool DrawAssetSlot(const char* label, const char* displayType, const char* payloadID, std::string& currentPath);

    void drawAssetInspector();
    void drawMaterialUI(MaterialData& data, const std::string& savePath);
};

#endif