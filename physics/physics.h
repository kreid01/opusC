#pragma once

#include "mode.h"
#include "scene.h"
#include <glm/glm.hpp>
#include <vector>

namespace Physics
{
    struct Bounds2D
    {
        glm::vec2 min;
        glm::vec2 max;
    };

    struct Bounds3D
    {
        glm::vec3 min;
        glm::vec3 max;
    };

    struct ObjectState
    {
        GameObject *object = nullptr;
        glm::vec3 position{0.0f};
        glm::vec3 velocity{0.0f};
        float animationElapsed = 0.0f;
    };

    struct SceneSnapshot
    {
        Scene *scene = nullptr;
        std::vector<ObjectState> objects;
    };

    Bounds2D hitbox_bounds_2d(const Scene &scene, const GameObject &object);
    Bounds3D hitbox_bounds_3d(const Scene &scene, const GameObject &object);
    bool overlaps(const Bounds2D &left, const Bounds2D &right);
    bool overlaps(const Bounds3D &left, const Bounds3D &right);
    bool overlaps_x(const Bounds2D &left, const Bounds2D &right);
    bool overlaps_xz(const Bounds3D &left, const Bounds3D &right);

    void capture_scene(Scene &scene, SceneSnapshot &snapshot);
    void restore_scene(Scene &scene, SceneSnapshot &snapshot);
    void step_scene(Scene &scene, Modes::Mode mode, float deltaTime);
}
