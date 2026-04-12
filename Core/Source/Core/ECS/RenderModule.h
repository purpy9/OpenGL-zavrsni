#ifndef RENDERMODULE_H
#define RENDERMODULE_H

#include "Core/Graphics/Model.h"
#include "Core/Graphics/Material.h"
#include "Module.h"

#include <memory>

class RenderModule : public Module {
public:
	std::shared_ptr<Model> model = nullptr;

	std::shared_ptr<Material> material = nullptr;

	std::string modelPath = "";
	std::string materialPath = "";

	bool visible = true;
	bool castsShadows = true;
	bool receivesShadows = true;
};

#endif