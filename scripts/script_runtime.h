#pragma once

#include "scene.h"
#include <filesystem>

namespace Scripts
{
    void update_object(GameObject &object, const std::string &scriptName, float deltaTime,
                       const std::filesystem::path &scriptsDirectory);
    void update_scene(Scene &scene, float deltaTime, const std::filesystem::path &scriptsDirectory);
    void unload_all();
}
