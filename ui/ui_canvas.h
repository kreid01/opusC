#pragma once

#include "json.h"
#include "scene.h"
#include <imgui.h>
#include <string>
#include <vector>

namespace GameUI
{
    void draw_editor(Scene &scene, const std::vector<AssetEntry> &assets);
    bool process_input(Scene &scene, ImVec2 origin, ImVec2 size, bool interactive);
    void render_runtime(const Scene &scene, ImVec2 origin, ImVec2 size);
    bool was_clicked(const std::string &elementId);
}
