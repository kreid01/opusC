#pragma once

#include "scene.h"
#include <string>

namespace Prefabs
{
    const GameObject *find_object(const Scene &scene, const std::string &objectId);
    bool can_set_parent(const Scene &scene, const GameObject &child, const GameObject &parent);
    GameObject resolved_properties(const Scene &scene, const GameObject &object);
    std::string resolved_script_name(const Scene &scene, const GameObject &object);
}
