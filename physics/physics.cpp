#include "physics.h"
#include "prefab.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace Physics
{
    namespace
    {
        constexpr float Gravity2D = 980.0f;
        constexpr float Gravity3D = 9.81f;

        void step_2d(Scene &scene, float deltaTime)
        {
            for (const auto &objectPointer : scene.objects)
            {
                GameObject &object = *objectPointer;
                if (!Prefabs::resolved_properties(scene, object).gravity)
                    continue;

                const Bounds2D previousBounds = hitbox_bounds_2d(scene, object);
                object.velocity.y += Gravity2D * deltaTime;
                object._position.y += object.velocity.y * deltaTime;
                const Bounds2D currentBounds = hitbox_bounds_2d(scene, object);

                float contactY = std::numeric_limits<float>::max();
                for (const auto &otherPointer : scene.objects)
                {
                    const GameObject &other = *otherPointer;
                    if (&other == &object || !Prefabs::resolved_properties(scene, other).rigidBody)
                        continue;

                    const Bounds2D otherBounds = hitbox_bounds_2d(scene, other);
                    const bool crossedSurface = previousBounds.max.y <= otherBounds.min.y + 0.5f &&
                                                currentBounds.max.y >= otherBounds.min.y;
                    if (overlaps_x(currentBounds, otherBounds) && object.velocity.y >= 0.0f && crossedSurface)
                        contactY = std::min(contactY, otherBounds.min.y);
                }

                if (contactY < std::numeric_limits<float>::max())
                {
                    object._position.y += contactY - currentBounds.max.y;
                    object.velocity.y = 0.0f;
                }
            }
        }

        void step_3d(Scene &scene, float deltaTime)
        {
            for (const auto &objectPointer : scene.objects)
            {
                GameObject &object = *objectPointer;
                if (!Prefabs::resolved_properties(scene, object).gravity)
                    continue;

                const Bounds3D previousBounds = hitbox_bounds_3d(scene, object);
                object.velocity.y -= Gravity3D * deltaTime;
                object._position.y += object.velocity.y * deltaTime;
                const Bounds3D currentBounds = hitbox_bounds_3d(scene, object);

                float contactY = -std::numeric_limits<float>::max();
                for (const auto &otherPointer : scene.objects)
                {
                    const GameObject &other = *otherPointer;
                    if (&other == &object || !Prefabs::resolved_properties(scene, other).rigidBody)
                        continue;

                    const Bounds3D otherBounds = hitbox_bounds_3d(scene, other);
                    const bool crossedSurface = previousBounds.min.y >= otherBounds.max.y - 0.01f &&
                                                currentBounds.min.y <= otherBounds.max.y;
                    if (overlaps_xz(currentBounds, otherBounds) &&
                        object.velocity.y <= 0.0f && crossedSurface)
                    {
                        contactY = std::max(contactY, otherBounds.max.y);
                    }
                }

                if (contactY > -std::numeric_limits<float>::max())
                {
                    object._position.y += contactY - currentBounds.min.y;
                    object.velocity.y = 0.0f;
                }
            }
        }
    }

    Bounds2D hitbox_bounds_2d(const Scene &scene, const GameObject &object)
    {
        const GameObject properties = Prefabs::resolved_properties(scene, object);
        const glm::vec2 center(object._position.x + object._scale.x * 0.5f + properties.hitbox.x,
                               object._position.y + object._scale.y * 0.5f + properties.hitbox.y);
        const glm::vec2 halfExtent = glm::abs(glm::vec2(object._scale)) * std::abs(properties.hitbox.w);
        return {center - halfExtent, center + halfExtent};
    }

    Bounds3D hitbox_bounds_3d(const Scene &scene, const GameObject &object)
    {
        const GameObject properties = Prefabs::resolved_properties(scene, object);
        const glm::vec3 center = object._position + glm::vec3(properties.hitbox);
        const glm::vec3 halfExtent = glm::abs(object._scale) * std::abs(properties.hitbox.w);
        return {center - halfExtent, center + halfExtent};
    }

    bool overlaps(const Bounds2D &left, const Bounds2D &right)
    {
        return left.max.x > right.min.x && left.min.x < right.max.x &&
               left.max.y > right.min.y && left.min.y < right.max.y;
    }

    bool overlaps(const Bounds3D &left, const Bounds3D &right)
    {
        return left.max.x > right.min.x && left.min.x < right.max.x &&
               left.max.y > right.min.y && left.min.y < right.max.y &&
               left.max.z > right.min.z && left.min.z < right.max.z;
    }

    bool overlaps_x(const Bounds2D &left, const Bounds2D &right)
    {
        return left.max.x > right.min.x && left.min.x < right.max.x;
    }

    bool overlaps_xz(const Bounds3D &left, const Bounds3D &right)
    {
        return left.max.x > right.min.x && left.min.x < right.max.x &&
               left.max.z > right.min.z && left.min.z < right.max.z;
    }

    void capture_scene(Scene &scene, SceneSnapshot &snapshot)
    {
        snapshot.scene = &scene;
        snapshot.objects.clear();
        snapshot.objects.reserve(scene.objects.size());
        for (const auto &object : scene.objects)
            snapshot.objects.push_back({object.get(), object->_position, object->velocity, object->animationElapsed});
    }

    void restore_scene(Scene &scene, SceneSnapshot &snapshot)
    {
        if (snapshot.scene == &scene)
        {
            for (const ObjectState &state : snapshot.objects)
            {
                if (state.object == nullptr)
                    continue;
                state.object->_position = state.position;
                state.object->velocity = state.velocity;
                state.object->animationElapsed = state.animationElapsed;
            }
        }
        snapshot.objects.clear();
        snapshot.scene = nullptr;
    }

    void step_scene(Scene &scene, Modes::Mode mode, float deltaTime)
    {
        if (deltaTime <= 0.0f)
            return;
        if (mode == Modes::Mode::Maker2D)
            step_2d(scene, deltaTime);
        else
            step_3d(scene, deltaTime);
    }
}
