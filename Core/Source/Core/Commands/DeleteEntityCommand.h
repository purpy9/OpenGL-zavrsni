#ifndef DELETE_ENTITY_COMMAND_H
#define DELETE_ENTITY_COMMAND_H

#include "Command.h"

#include "../Engine/Types.h"

#include <string>
#include <vector>

class Stage;
class AssetManager;

class DeleteEntityCommand : public ICommand {
public:
    DeleteEntityCommand(Stage& stage, AssetManager& assetManager, std::vector<EntityID>& selectedEntities, EntityID& pendingModelTracker, EntityID entityID);

    void Execute() override;
    void Undo() override;

private:
    Stage& m_stage;
    AssetManager& m_assetManager;
    std::vector<EntityID>& m_selectedEntities;
    EntityID& m_pendingModelTracker;
    EntityID m_entityID;

    std::string m_serializedData;
};

#endif // DELETE_ENTITY_COMMAND_H