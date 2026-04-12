#ifndef CREATE_ENTITY_COMMAND_H
#define CREATE_ENTITY_COMMAND_H

#include "Command.h"

#include "../Engine/Types.h"

#include <string>
#include <vector> // <-- Add this

class Stage;
class AssetManager;

class CreateEntityCommand : public ICommand {
public:
    // Update constructor to take selectedEntities
    CreateEntityCommand(Stage& stage, AssetManager& assetManager, std::vector<EntityID>& selectedEntities, EntityID entityID);

    void Execute() override;
    void Undo() override;

private:
    Stage& m_stage;
    AssetManager& m_assetManager;
    std::vector<EntityID>& m_selectedEntities; // <-- Add this
    EntityID m_entityID;

    std::string m_serializedData;
    bool m_firstRun = true;
};

#endif // CREATE_ENTITY_COMMAND_H