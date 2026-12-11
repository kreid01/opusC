#include "prefab.h"
#include <unordered_set>

namespace Prefabs
{
    namespace
    {
        const GameObject *find_object_recursive(const Scene &scene, const std::string &objectId)
        {
            if (objectId.empty())
                return nullptr;
            for (const auto &object : scene.objects)
            {
                if (object && object->objectId == objectId)
                    return object.get();
            }
            return nullptr;
        }

        GameObject resolve(const Scene &scene, const GameObject &object,
                           std::unordered_set<std::string> &visited)
        {
            GameObject result = object;
            if (object.parentId.empty() || !visited.insert(object.objectId).second)
                return result;

            const GameObject *parent = find_object_recursive(scene, object.parentId);
            if (parent == nullptr)
                return result;

            const GameObject inherited = resolve(scene, *parent, visited);
            if (!object.overrideAppearance)
            {
                result.assetId = inherited.assetId;
                result.texture = inherited.texture;
                result.colour = inherited.colour;
                result.flipped = inherited.flipped;
                result.spriteUV = inherited.spriteUV;
                result.useSpriteUV = inherited.useSpriteUV;
                result.spriteAnimated = inherited.spriteAnimated;
                result.animationFrameWidth = inherited.animationFrameWidth;
                result.animationFrameHeight = inherited.animationFrameHeight;
                result.animationFrameRects = inherited.animationFrameRects;
                result.animationClips = inherited.animationClips;
                result.currentAnimation = inherited.currentAnimation;
                result.animationFrameCount = inherited.animationFrameCount;
                result.animationStartFrame = inherited.animationStartFrame;
                result.animationColumns = inherited.animationColumns;
                result.animationMargin = inherited.animationMargin;
                result.animationSpacing = inherited.animationSpacing;
                result.animationFPS = inherited.animationFPS;
                result.animationLoop = inherited.animationLoop;
                result.animationElapsed = inherited.animationElapsed;
            }
            if (!object.overridePhysics)
            {
                result.hitbox = inherited.hitbox;
                result.showhitbox = inherited.showhitbox;
                result.gravity = inherited.gravity;
                result.rigidBody = inherited.rigidBody;
            }
            if (!object.overrideHealth)
            {
                result.health = inherited.health;
                result.hitVfxPreset = inherited.hitVfxPreset;
                result.deathVfxPreset = inherited.deathVfxPreset;
            }
            if (!object.overrideAttacks)
                result.attackIds = inherited.attackIds;
            visited.erase(object.objectId);
            return result;
        }
    }

    const GameObject *find_object(const Scene &scene, const std::string &objectId)
    {
        return find_object_recursive(scene, objectId);
    }

    bool can_set_parent(const Scene &scene, const GameObject &child, const GameObject &parent)
    {
        if (child.objectId == parent.objectId)
            return false;

        std::unordered_set<std::string> visited;
        const GameObject *current = &parent;
        while (current != nullptr && visited.insert(current->objectId).second)
        {
            if (current->objectId == child.objectId)
                return false;
            current = find_object_recursive(scene, current->parentId);
        }
        return true;
    }

    GameObject resolved_properties(const Scene &scene, const GameObject &object)
    {
        std::unordered_set<std::string> visited;
        return resolve(scene, object, visited);
    }

    std::string resolved_script_name(const Scene &scene, const GameObject &object)
    {
        std::unordered_set<std::string> visited;
        const GameObject *current = &object;
        while (current != nullptr && visited.insert(current->objectId).second)
        {
            if (!current->scriptName.empty())
                return current->scriptName;

            const GameObject *parent = find_object_recursive(scene, current->parentId);
            if (parent == nullptr)
                return current->name;
            current = parent;
        }
        return object.name;
    }
}
