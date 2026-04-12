#include "MangoEditor.h"
#include "Core/Engine/Logger.h"

int main() {
    Logger::Init();
    MANGO_CORE_INFO << "Starting Mango Engine...";

    MangoEditor* editor = new MangoEditor();
    editor->Run();
    delete editor;

    MANGO_CORE_INFO << "Shutting down...";
    Logger::Shutdown();

    return 0;
}