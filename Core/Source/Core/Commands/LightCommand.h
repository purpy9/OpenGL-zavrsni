#ifndef LIGHT_COMMAND_H
#define LIGHT_COMMAND_H

#include "Command.h"

#include "../Engine/Types.h"
#include "../ECS/LightModule.h"

class Stage;

class LightCommand : public ICommand {
public:
    LightCommand(Stage& stage, EntityID entityID, const LightModule& oldData, const LightModule& newData);

    void Execute() override;
    void Undo() override;

private:
    Stage& m_stage;
    EntityID m_entityID;
    LightModule m_oldData;
    LightModule m_newData;
};

#endif // LIGHT_COMMAND_H