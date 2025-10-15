#ifndef PANEL_H
#define PANEL_H

#include <memory>
#include <string>
class Stage;
class EventBus;

class Panel {
public:
	virtual ~Panel() = default;
	virtual void Draw() = 0;
	virtual const char* GetPanelName() const = 0;
};

#endif