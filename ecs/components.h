#pragma once

#include "registry.h"
#include "object.h"
#include "attack_library.h"
#include <glm/glm.hpp>
#include <cstdint>
#include <vector>

class GameObject;

namespace ECS
{
    // Runtime bridge to the current editor-authored object. Gameplay systems can
    // use this to identify a scene entity while the renderer is being migrated.
    struct SceneObjectLink
    {
        ::GameObject *object = nullptr;
    };

    // Common spatial data. Keep components small and focused; an entity can
    // have any combination of components without needing a special subclass.
    struct Transform
    {
        glm::vec3 position{0.0f};
        glm::vec3 rotation{0.0f}; // Euler angles, in radians.
        glm::vec3 scale{1.0f};
    };

    struct Velocity
    {
        glm::vec3 unitsPerSecond{0.0f};
    };

    // Collision shape in local units. The current starter uses an AABB centered
    // on the entity; hitbox.xyz is its local offset and hitbox.w its size factor.
    struct Collider
    {
        glm::vec4 hitbox{0.0f, 0.0f, 0.0f, 0.5f};
        bool enabled = true;
    };

    // A rigid body can block falling bodies (solid) and carries its velocity.
    struct RigidBody
    {
        glm::vec3 velocity{0.0f};
        bool solid = false;
    };

    // Presence of this component enables gravity. The editor's existing 2D
    // and 3D gravity values are selected by the preview mode for now.
    struct Gravity
    {
        bool enabled = true;
    };

    // Used by collision resolution to detect crossing a platform between frames.
    struct PreviousPosition
    {
        glm::vec3 value{0.0f};
    };

    // Attach this to an entity that should receive keyboard state. Bind key
    // codes during entity setup; the input system fills down/pressed/released.
    struct KeyState
    {
        int keyCode = 0;
        bool down = false;
        bool pressed = false;
        bool released = false;
    };

    struct KeyboardInput
    {
        std::vector<KeyState> keys;

        KeyState &bind(int keyCode)
        {
            for (KeyState &key : keys)
                if (key.keyCode == keyCode)
                    return key;
            keys.push_back(KeyState{keyCode});
            return keys.back();
        }

        const KeyState *find(int keyCode) const
        {
            for (const KeyState &key : keys)
                if (key.keyCode == keyCode)
                    return &key;
            return nullptr;
        }

        bool is_down(int keyCode) const
        {
            const KeyState *key = find(keyCode);
            return key != nullptr && key->down;
        }

        bool was_pressed(int keyCode) const
        {
            const KeyState *key = find(keyCode);
            return key != nullptr && key->pressed;
        }

        bool was_released(int keyCode) const
        {
            const KeyState *key = find(keyCode);
            return key != nullptr && key->released;
        }
    };

    // Simple horizontal player control. Input key codes are supplied by the
    // platform/input layer; movement speed is measured in world units/second.
    struct PlayerMovement
    {
        int leftKey = 65;  // GLFW_KEY_A
        int rightKey = 68; // GLFW_KEY_D
        float speed = 5.0f;
        int jumpKey = 32; // GLFW_KEY_SPACE
        float jumpSpeed2D = 500.0f;
        float jumpSpeed3D = 5.0f;
    };

    // Set by vertical collision resolution when the entity is standing on a
    // solid surface. Jumping is only allowed while this is true.
    struct Grounded
    {
        bool value = false;
    };

    // Runtime state for the named clips stored on a GameObject. Gameplay
    // systems can call play("attack") and inspect finished to implement
    // transitions back to walk/idle after one-shot actions.
    struct AnimationController
    {
        std::string currentClip;
        float elapsed = 0.0f;
        bool playing = true;
        bool finished = false;
        bool changeRequested = false;
        bool attackHeld = false;
        std::uint64_t playSerial = 0;

        void play(const std::string &clipName, bool restart = true)
        {
            if (clipName.empty())
                return;
            if (currentClip != clipName || restart)
                elapsed = 0.0f;
            currentClip = clipName;
            playing = true;
            finished = false;
            changeRequested = true;
            ++playSerial;
        }

        bool is_finished() const { return finished; }
    };

    // HealthSystem clamps current health into [0, maximum].
    struct Health
    {
        float current = 100.0f;
        float maximum = 100.0f;
        bool dead = false;
    };

    struct HitFlash
    {
        float remaining = 0.0f;
        float duration = 0.12f;
    };

    struct AttackState
    {
        std::uint64_t lastHitPlaySerial = 0;
    };

    // One-shot visual effect request. The editor consumes these after an ECS
    // update and routes them to the active maker's VFX renderer.
    struct VFXEvent
    {
        std::string preset;
        glm::vec3 position{0.0f};
        glm::vec3 scale{1.0f};
    };

    struct HealthVFX
    {
        std::string onHit;
        std::string onDeath;
    };

    struct AttackEmitter
    {
        std::vector<Attacks::Definition> attacks;
        float cooldownRemaining = 0.5f;
        std::size_t nextAttack = 0;
    };

    struct Projectile
    {
        Entity owner = InvalidEntity;
        float damage = 1.0f;
        float lifetime = 3.0f;
        float hitboxScale = 0.25f;
        float size = 24.0f;
        glm::vec4 tint{1.0f};
        std::string spriteAssetId;
        std::string impactVfx;
    };

    // A short lived component used as a message: create one on an entity to
    // request damage to a target. CombatSystem consumes and destroys it.
    struct DamageRequest
    {
        Entity target = InvalidEntity;
        float amount = 0.0f;
    };

    // ProgressionSystem consumes whole levels while current XP meets the
    // threshold. An eventual game can replace this with its own curve/rewards.
    struct Experience
    {
        int level = 1;
        float current = 0.0f;
        float nextLevel = 100.0f;
        float thresholdMultiplier = 1.25f;
    };

    // Currency is deliberately just data for inventory, shops, and rewards to use.
    struct Currency
    {
        int amount = 0;
    };
}
