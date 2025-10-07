#ifndef RENDERMODULE_H
#define RENDERMODULE_H

#include "Module.h"
#include "Model.h"
#include "Material.h"
#include <memory>

class RenderModule : public Module {
public:
	std::shared_ptr<Model> model = nullptr;

	std::shared_ptr<Material> material = nullptr;

	bool visible = true;
	bool castsShadows = true;
	bool receivesShadows = true;
};

#endif