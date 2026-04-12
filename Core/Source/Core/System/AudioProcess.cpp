#include "AudioProcess.h"

#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"

#include "../ECS/AudioModules.h"
#include "../ECS/TransformModule.h"
#include "../ECS/Stage.h"
#include "../ECS/Entity.h"
#include "../Engine/Logger.h"

AudioProcess::AudioProcess() {
	m_audioEngine = new ma_engine();
}

AudioProcess::~AudioProcess() {
	Shutdown();
}

void AudioProcess::Init() {
	ma_result result = ma_engine_init(NULL, (ma_engine*)m_audioEngine);
	if (result != MA_SUCCESS)
		MANGO_CORE_ERROR << "CRITICAL ERROR: Failed to initialize Miniaudio Engine!" << "\n";
}

void AudioProcess::Update(Stage& stage, const glm::vec3& listenerPos, const glm::vec3& listenerFront, const glm::vec3& listenerUp) {
    ma_engine* engine = (ma_engine*)m_audioEngine;
    if (!engine) return;

    // 1. UPDATE THE RECEIVER (Ears)
    // Now the Audio Engine just listens to wherever we tell it to!
    ma_engine_listener_set_position(engine, 0, listenerPos.x, listenerPos.y, listenerPos.z);
    ma_engine_listener_set_direction(engine, 0, listenerFront.x, listenerFront.y, listenerFront.z);
    ma_engine_listener_set_world_up(engine, 0, listenerUp.x, listenerUp.y, listenerUp.z);

    // 2. UPDATE THE SOURCES (The Speakers)
    for (auto& [id, entity] : stage.GetEntities()) {
        auto* source = entity->GetModule<AudioSourceModule>();
        auto* transform = entity->GetModule<TransformModule>();

        if (source) {
            // Load sound if path exists but handle doesn't
            if (source->_soundHandle == nullptr && !source->audioFilePath.empty()) {
                ma_sound* newSound = new ma_sound();
                ma_result result = ma_sound_init_from_file(engine, source->audioFilePath.c_str(), 0, NULL, NULL, newSound);

                if (result == MA_SUCCESS) {
                    source->_soundHandle = newSound;
                    if (source->playOnAwake) {
                        ma_sound_start(newSound);
                        source->_isPlaying = true;
                    }
                }
                else {
                    MANGO_CORE_ERROR << "AudioProcess: Failed to load: " << source->audioFilePath << "\n";
                    delete newSound;
                    source->audioFilePath = "";
                }
            }

            // Sync Parameters
            if (source->_soundHandle) {
                ma_sound* sound = (ma_sound*)source->_soundHandle;

                ma_sound_set_volume(sound, source->volume);
                ma_sound_set_pitch(sound, source->pitch);
                ma_sound_set_looping(sound, source->loop ? MA_TRUE : MA_FALSE);
                ma_sound_set_spatialization_enabled(sound, source->isSpatial ? MA_TRUE : MA_FALSE);

                // Update 3D Position
                if (source->isSpatial && transform) {
                    const glm::vec3 pos = transform->WorldMatrix[3];
                    ma_sound_set_position(sound, pos.x, pos.y, pos.z);
                    ma_sound_set_min_distance(sound, source->minDistance);
                    ma_sound_set_max_distance(sound, source->maxDistance);
                }

                bool isActuallyPlaying = ma_sound_is_playing(sound) == MA_TRUE;
                bool isAtEnd = ma_sound_at_end(sound) == MA_TRUE;

                // Get the literal playback cursor position
                ma_uint64 cursor = 0;
                ma_sound_get_cursor_in_pcm_frames(sound, &cursor);

                if (source->_isPlaying) {
                    if (!isActuallyPlaying) {
                        // 1. Natural Finish
                        // If it reached the end AND the cursor isn't at 0, it naturally finished playing!
                        if (isAtEnd && cursor > 0 && !source->loop) {
                            source->_isPlaying = false;                   // Toggle UI to "Play"
                            ma_sound_seek_to_pcm_frame(sound, 0);         // Rewind
                        }
                        // 2. Start Request
                        else {
                            // User clicked "Play" (or it's a looping sound). Start the audio!
                            // (We force a rewind here just in case a previous thread seek lagged)
                            if (isAtEnd) {
                                ma_sound_seek_to_pcm_frame(sound, 0);
                            }
                            ma_sound_start(sound);
                        }
                    }
                }
                else {
                    // 3. Stop Request
                    if (isActuallyPlaying) {
                        // User clicked "Stop", instantly halt and rewind!
                        ma_sound_stop(sound);
                        ma_sound_seek_to_pcm_frame(sound, 0);
                    }
                }
            }
        }
    }
}

void AudioProcess::Shutdown() {
    if (m_audioEngine) {
        ma_engine_uninit((ma_engine*)m_audioEngine);
        delete (ma_engine*)m_audioEngine;

        m_audioEngine = nullptr;
    }
}