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
