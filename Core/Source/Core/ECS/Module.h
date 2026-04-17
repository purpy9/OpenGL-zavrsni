#ifndef MODULE_H
#define MODULE_H

class Entity;

class Module {
public:
	virtual ~Module() = default;
	Entity* entity = nullptr;
};

#endif // !MODULE_H