#pragma once

#include "object.h"

#if defined(_WIN32)
#define OPUSC_SCRIPT_EXPORT __declspec(dllexport)
#else
#define OPUSC_SCRIPT_EXPORT __attribute__((visibility("default")))
#endif

// Each object script must export this function from its matching .cpp file.
// The matching .h file may be used for that script's own declarations.
extern "C" OPUSC_SCRIPT_EXPORT void opus_object_update(GameObject *object, float deltaTime);

struct OpusScriptAPI
{
    bool (*playSound)(const char *filePath);
    bool (*playMusic)(const char *filePath, bool loop);
    void (*stopMusic)();
    void (*setMusicVolume)(float volume);
    void (*setMasterVolume)(float volume);
    bool (*uiWasClicked)(const char *elementId);
};

// Optional newer entry point. Scripts can use the callbacks without linking
// against the application executable or the audio library directly.
extern "C" OPUSC_SCRIPT_EXPORT void opus_object_update_with_api(
    GameObject *object, float deltaTime, const OpusScriptAPI *api);
