#ifndef AUDIOPROCESS_H
#define AUDIOPROCESS_H

#include <glm.hpp>

class Stage;

class AudioProcess {
public:
	AudioProcess();
	~AudioProcess();

	void Init();
	void Update(Stage& stage, const glm::vec3& listenerPos, const glm::vec3& listenerFront, const glm::vec3& listenerUp);
	void Shutdown();

private:
	void* m_audioEngine = nullptr;
};

#endif // !AUDIOPROCESS_H