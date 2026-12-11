#pragma once

#include "object.h"
#include "scene.h"
#include <memory>
#include <string>
#include <vector>

enum class MakerTransformTool
{
    Translate,
    Rotate,
    Scale,
    Hitbox
};

struct RuntimeProjectileVisual
{
    glm::vec3 position{0.0f};
    glm::vec3 size{1.0f};
    glm::vec4 tint{1.0f};
    std::string spriteAssetId;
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
    void queue_transient_vfx(const std::string &preset, const glm::vec3 &position,
                             const glm::vec3 &scale);
    void clear_transient_vfx() { transientVfx.clear(); }
    void set_runtime_projectiles(std::vector<RuntimeProjectileVisual> visuals)
    {
        runtimeProjectiles = std::move(visuals);
    }
    void clear_runtime_projectiles() { runtimeProjectiles.clear(); }

protected:
    struct TransientVFX
    {
        std::string preset;
        glm::vec3 position{0.0f};
        glm::vec3 scale{1.0f};
        float elapsed = 0.0f;
    };

    std::vector<TransientVFX> transientVfx;
    std::vector<RuntimeProjectileVisual> runtimeProjectiles;

private:
    Scene fallbackScene{"Unsaved Scene"};
    Scene *activeScene = &fallbackScene;
};
