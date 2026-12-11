#pragma once

#include "registry.h"
#include <functional>
#include <utility>
#include <vector>

namespace ECS
{
    // The World owns entities/components and calls registered systems once per
    // update. Add gameplay systems in systems.h or register your own with
    // add_system(); deltaTime is measured in seconds.
    class World
    {
    public:
        using System = std::function<void(Registry &, float)>;

        Registry &registry() { return m_registry; }
        const Registry &registry() const { return m_registry; }

        void add_system(System system) { m_systems.push_back(std::move(system)); }

        void update(float deltaTime)
        {
            if (deltaTime <= 0.0f)
                return;
            for (System &system : m_systems)
                system(m_registry, deltaTime);
        }

        void clear()
        {
            m_registry = Registry{};
            m_systems.clear();
        }

    private:
        Registry m_registry;
        std::vector<System> m_systems;
    };
}
