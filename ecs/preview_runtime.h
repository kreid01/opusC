#pragma once

#include "mode.h"
#include "scene.h"
#include "attack_library.h"
#include "world.h"
#include <filesystem>
#include <functional>
#include <utility>
#include <vector>

namespace ECS
{
    // Bridges editable scene objects into an ECS world for Play mode. The editor
    // still owns scene objects; runtime movement, scripts, gravity, and platform
    // collisions are processed as ECS components/systems and synced for drawing.
    class PreviewRuntime
    {
    public:
        using EntitySetup = std::function<void(Registry &, Entity, GameObject &)>;

        // Register custom gameplay systems before Play starts. They are
        // reinstalled whenever a preview starts, after the core data systems.
        void add_system(World::System system) { m_customSystems.push_back(std::move(system)); }
        // Runs once for each scene object when Play starts. Use it to add
        // game-specific components such as Health to named/marked objects.
        void add_entity_setup(EntitySetup setup) { m_entitySetups.push_back(std::move(setup)); }
        void start(Scene &scene, Modes::Mode mode, const std::filesystem::path &scriptsDirectory,
                   const Attacks::Library *attackLibrary = nullptr);
        void update(float deltaTime);
        void stop();

        bool active() const { return m_scene != nullptr; }
        World &world() { return m_world; }
        const World &world() const { return m_world; }

    private:
        struct ObjectSnapshot
        {
            GameObject *object = nullptr;
            glm::vec3 position{0.0f};
            glm::vec3 scale{1.0f};
            glm::vec3 rotation3D{0.0f};
            glm::vec3 velocity{0.0f};
            float rotation2D = 0.0f;
            float animationElapsed = 0.0f;
            std::string currentAnimation;
            bool spriteAnimated = false;
            bool flipped = false;
            float health = 0.0f;
            float flashAmount = 0.0f;
            bool runtimeHidden = false;
        };

        World m_world;
        Scene *m_scene = nullptr;
        std::filesystem::path m_scriptsDirectory;
        std::vector<ObjectSnapshot> m_snapshot;
        std::vector<World::System> m_customSystems;
        std::vector<EntitySetup> m_entitySetups;
    };
}
