#pragma once

#include "object.h"
#include "scene.h"
#include <memory>
#include <vector>

enum class MakerTransformTool
{
    Translate,
    Rotate,
    Scale
};

class MakerScene
{
public:
    MakerTransformTool transformTool = MakerTransformTool::Translate;
    bool snappingEnabled = false;
    float snapStep = 1.0f;

    void set_scene(Scene *scene) { activeScene = scene != nullptr ? scene : &fallbackScene; }
    Scene &scene() { return *activeScene; }
    std::vector<std::unique_ptr<GameObject>> &objects() { return activeScene->objects; }
    int &selected_object() { return activeScene->selectedObject; }

    void add_game_object(std::unique_ptr<GameObject> object);
    void delete_game_object(int index);
    void manipulate_selected_object(float x, float y, float width, float height,
                                    const glm::mat4 &view, const glm::mat4 &projection,
                                    bool planar);
    void draw_hitbox_overlays(float x, float y, float width, float height,
                              const glm::mat4 &view, const glm::mat4 &projection,
                              bool planar);

private:
    Scene fallbackScene{"Unsaved Scene"};
    Scene *activeScene = &fallbackScene;
};
