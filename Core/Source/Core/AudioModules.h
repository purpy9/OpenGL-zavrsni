#ifndef AUDIOMODULES_H
#define AUDIOMODULES_H

#include "Module.h"
#include <string>

// The "Ears" of your scene (Attach this to your Camera entity)
struct AudioReceiverModule : public Module {
	bool isActive = true;
};

// The "Speakers" of your scene
struct AudioSourceModule : public Module {
    std::string audioFilePath;
    float volume = 1.0f;
    float pitch = 1.0f;
    bool loop = false;
    bool playOnAwake = true;

    // 3D Spatial Audio Settings
    bool isSpatial = true;
    float minDistance = 1.0f;  // Distance where sound is at max volume
    float maxDistance = 50.0f; // Distance where sound fades to zero

    // Internal engine state (Hidden from UI)
    bool _isPlaying = false;
    void* _soundHandle = nullptr; // Pointer to the miniaudio sound object
};

#endif // !AUDIOMODULES_H