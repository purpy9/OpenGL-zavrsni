#ifndef CLIPBOARDMANAGER_H
#define CLIPBOARDMANAGER_H

#include "Types.h"
#include <vector>
#include <string>
#include <memory>
#include <unordered_map>

class Stage;
class Entity;
class Model;
class Shader;

class ClipboardManager {
public:
    void Copy(Stage& stage, const std::vector<EntityID>& selectedEntities);
    void Cut(Stage& stage, std::vector<EntityID>& selectedEntities);
    std::vector<EntityID> Paste(Stage& stage,
        std::unordered_map<std::string, std::shared_ptr<Model>>& modelCache,
        std::shared_ptr<Shader> mainShader);

    bool HasData() const { return !m_clipboardJSON.empty(); }
    bool IsCut() const { return m_isCut; }
    void ClearCutData();

private:
    std::string m_clipboardJSON;
    bool m_isCut = false;
    std::vector<EntityID> m_originalEntityIDs;

    void CaptureHierarchy(Stage& stage, const std::vector<EntityID>& selectedEntities);
};

#endif // !CLIPBOARDMANAGER_H