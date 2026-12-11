#include "preview_runtime.h"
#include "components.h"
#include "systems.h"
#include "prefab.h"
#include "script_runtime.h"
#include "logger.h"
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <algorithm>
#include <cctype>
#include <system_error>

namespace ECS
{
    namespace
    {
        bool is_player_name(const std::string &name)
        {
            std::string normalized = name;
            std::transform(normalized.begin(), normalized.end(), normalized.begin(),
                           [](unsigned char character)
                           { return static_cast<char>(std::tolower(character)); });
            return normalized == "player";
        }

        // The ECS Script component links the existing native object script
        // format to the corresponding ECS entity during this first migration.
        struct ScriptBinding
        {
            GameObject *object = nullptr;
            std::string scriptName;
            Modes::Mode mode = Modes::Mode::Maker3D;
        };

        void copy_object_to_ecs(GameObject &object, Transform &transform,
                                RigidBody &body, Modes::Mode mode)
        {
            transform.position = object._position;
            transform.scale = object._scale;
            if (mode == Modes::Mode::Maker2D)
                transform.rotation.z = glm::radians(object.rotate);
            else
                transform.rotation = object.rotation3D;
            body.velocity = object.velocity;
        }

        void copy_ecs_to_object(const Transform &transform, const RigidBody &body,
                                GameObject &object, Modes::Mode mode)
        {
            object._position = transform.position;
            object._scale = transform.scale;
            if (mode == Modes::Mode::Maker2D)
                object.rotate = glm::degrees(transform.rotation.z);
            else
                object.rotation3D = transform.rotation;
            object.velocity = body.velocity;
        }
    }

    void PreviewRuntime::start(Scene &scene, Modes::Mode mode,
                               const std::filesystem::path &scriptsDirectory,
                               const Attacks::Library *attackLibrary)
    {
        stop();
        m_scene = &scene;
        m_scriptsDirectory = scriptsDirectory;
        m_snapshot.reserve(scene.objects.size());

        std::error_code error;
        std::filesystem::create_directories(m_scriptsDirectory, error);
        if (error)
            Logger::log("Could not access scripts directory: " + error.message());

        m_world = World{};
        install_core_systems(m_world);
        for (const World::System &system : m_customSystems)
            m_world.add_system(system);

        Registry &registry = m_world.registry();
        for (const auto &objectPointer : scene.objects)
        {
            if (objectPointer == nullptr)
                continue;

            GameObject &object = *objectPointer;
            m_snapshot.push_back({&object, object._position, object._scale, object.rotation3D,
                                  object.velocity, object.rotate, object.animationElapsed,
                                  object.currentAnimation, object.spriteAnimated, object.flipped,
                                  object.health, object.flashAmount, object.runtimeHidden});

            const GameObject effective = Prefabs::resolved_properties(scene, object);
            const Entity entity = registry.create();
            Transform transform;
            transform.position = object._position;
            transform.scale = object._scale;
            transform.rotation = mode == Modes::Mode::Maker2D
                                     ? glm::vec3(0.0f, 0.0f, glm::radians(object.rotate))
                                     : object.rotation3D;
            registry.emplace<Transform>(entity, transform);
            registry.emplace<SceneObjectLink>(entity, SceneObjectLink{&object});
            registry.emplace<RigidBody>(entity, RigidBody{object.velocity, effective.rigidBody});
            registry.emplace<Collider>(entity, Collider{effective.hitbox, true});
            registry.emplace<PreviousPosition>(entity, PreviousPosition{object._position});
            if (effective.gravity)
                registry.emplace<Gravity>(entity);

            // Let project-specific setup add or override ECS components before
            // the preview supplies defaults for health, attacks, and animation.
            for (const EntitySetup &setup : m_entitySetups)
                setup(registry, entity, object);

            if (!object.animationClips.empty() && !registry.has<AnimationController>(entity))
            {
                AnimationController &animation = registry.emplace<AnimationController>(entity);
                if (!object.currentAnimation.empty())
                    animation.play(object.currentAnimation);
            }
            if (!registry.has<Health>(entity) &&
                (effective.health > 0.0f || is_player_name(object.name)))
            {
                const float startingHealth = effective.health > 0.0f ? effective.health : 10.0f;
                registry.emplace<Health>(entity, Health{startingHealth, startingHealth, false});
            }
            if (!registry.has<HealthVFX>(entity) && registry.has<Health>(entity))
            {
                registry.emplace<HealthVFX>(entity,
                                            HealthVFX{effective.hitVfxPreset, effective.deathVfxPreset});
            }
            if (attackLibrary != nullptr && !effective.attackIds.empty() &&
                !registry.has<AttackEmitter>(entity))
            {
                AttackEmitter emitter;
                for (const std::string &attackId : effective.attackIds)
                    if (const Attacks::Definition *attack = attackLibrary->find(attackId))
                        emitter.attacks.push_back(*attack);
                if (!emitter.attacks.empty())
                    registry.emplace<AttackEmitter>(entity, std::move(emitter));
            }

            if (is_player_name(object.name))
            {
                KeyboardInput *input = registry.try_get<KeyboardInput>(entity);
                if (input == nullptr)
                    input = &registry.emplace<KeyboardInput>(entity);
                input->bind(GLFW_KEY_A);
                input->bind(GLFW_KEY_D);
                input->bind(GLFW_KEY_SPACE);
                if (!registry.has<Grounded>(entity))
                    registry.emplace<Grounded>(entity);
                if (registry.has<AnimationController>(entity) && !registry.has<AttackState>(entity))
                    registry.emplace<AttackState>(entity);
                if (!registry.has<PlayerMovement>(entity))
                {
                    const bool is2D = mode == Modes::Mode::Maker2D;
                    const float speed = is2D ? 650.0f : 8.0f;
                    registry.emplace<PlayerMovement>(entity,
                                                     PlayerMovement{GLFW_KEY_A, GLFW_KEY_D, speed,
                                                                    GLFW_KEY_SPACE, is2D ? 750.0f : 7.5f});
                }
            }

            registry.emplace<ScriptBinding>(entity, ScriptBinding{
                                                        &object, Prefabs::resolved_script_name(scene, object), mode});
        }

        // These systems run in order: object scripts, gravity, collision
        // response, then copy ECS transforms back for the renderer.
        m_world.add_system([scriptsDirectory](Registry &activeRegistry, float deltaTime)
                           {
            for (Entity entity : activeRegistry.view<Transform, RigidBody, ScriptBinding>())
            {
                ScriptBinding &binding = activeRegistry.get<ScriptBinding>(entity);
                if (binding.object == nullptr)
                    continue;
                Transform &transform = activeRegistry.get<Transform>(entity);
                RigidBody &body = activeRegistry.get<RigidBody>(entity);
                copy_ecs_to_object(transform, body, *binding.object, binding.mode);
                Scripts::update_object(*binding.object, binding.scriptName, deltaTime, scriptsDirectory);
                copy_object_to_ecs(*binding.object, transform, body, binding.mode);
            } });

        // The keyboard polling system is registered as a custom system before
        // Preview starts. Add player movement afterward so it consumes this
        // frame's input state and then lets gravity/collision run as usual.
        m_world.add_system([mode](Registry &activeRegistry, float deltaTime)
                           { Systems::player_movement(activeRegistry, deltaTime, mode); });
        m_world.add_system([](Registry &activeRegistry, float deltaTime)
                           { Systems::animation(activeRegistry, deltaTime); });
        m_world.add_system([mode](Registry &activeRegistry, float)
                           { Systems::player_attack(activeRegistry, mode); });
        m_world.add_system([](Registry &activeRegistry, float deltaTime)
                           { Systems::hit_flash(activeRegistry, deltaTime); });

        install_physics_systems(m_world, mode);
        m_world.add_system([mode](Registry &activeRegistry, float deltaTime)
                           { Systems::enemy_attack_emitters(activeRegistry, deltaTime, mode); });
        m_world.add_system([mode](Registry &activeRegistry, float deltaTime)
                           { Systems::projectile_motion_and_collision(activeRegistry, deltaTime, mode); });
        m_world.add_system([](Registry &activeRegistry, float)
                           {
            for (Entity entity : activeRegistry.view<Transform, RigidBody, ScriptBinding>())
            {
                const ScriptBinding &binding = activeRegistry.get<ScriptBinding>(entity);
                if (binding.object != nullptr)
                    copy_ecs_to_object(activeRegistry.get<Transform>(entity),
                                       activeRegistry.get<RigidBody>(entity), *binding.object, binding.mode);
            } });
    }

    void PreviewRuntime::update(float deltaTime)
    {
        if (m_scene != nullptr)
            m_world.update(deltaTime);
    }

    void PreviewRuntime::stop()
    {
        for (const ObjectSnapshot &state : m_snapshot)
        {
            if (state.object == nullptr)
                continue;
            state.object->_position = state.position;
            state.object->_scale = state.scale;
            state.object->rotation3D = state.rotation3D;
            state.object->velocity = state.velocity;
            state.object->rotate = state.rotation2D;
            state.object->animationElapsed = state.animationElapsed;
            state.object->currentAnimation = state.currentAnimation;
            state.object->spriteAnimated = state.spriteAnimated;
            state.object->flipped = state.flipped;
            state.object->health = state.health;
            state.object->flashAmount = state.flashAmount;
            state.object->runtimeHidden = state.runtimeHidden;
        }
        m_snapshot.clear();
        m_scene = nullptr;
        m_scriptsDirectory.clear();
        m_world.clear();
    }
}
