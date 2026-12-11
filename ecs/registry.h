#pragma once

#include <cstdint>
#include <limits>
#include <memory>
#include <stdexcept>
#include <typeindex>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace ECS
{
    // An entity is just an ID. Its behavior and data come from its components,
    // rather than from a class hierarchy such as Player : Character : Actor.
    using Entity = std::uint32_t;
    inline constexpr Entity InvalidEntity = std::numeric_limits<Entity>::max();

    class Registry
    {
        struct StorageBase
        {
            virtual ~StorageBase() = default;
            virtual void erase(Entity entity) = 0;
        };

        template <typename Component>
        struct Storage final : StorageBase
        {
            std::unordered_map<Entity, Component> components;

            void erase(Entity entity) override { components.erase(entity); }
        };

    public:
        Entity create()
        {
            if (m_nextEntity == InvalidEntity)
                throw std::overflow_error("ECS entity ID space is exhausted");

            const Entity entity = m_nextEntity++;
            m_alive.insert(entity);
            return entity;
        }

        void destroy(Entity entity)
        {
            if (!valid(entity))
                return;

            for (auto &[type, storage] : m_storages)
                storage->erase(entity);
            m_alive.erase(entity);
        }

        bool valid(Entity entity) const { return m_alive.contains(entity); }

        template <typename Component, typename... Args>
        Component &emplace(Entity entity, Args &&...args)
        {
            require_valid(entity);
            auto &components = storage<Component>().components;
            auto [it, inserted] = components.try_emplace(entity, std::forward<Args>(args)...);
            if (!inserted)
                throw std::logic_error("Entity already has this component");
            return it->second;
        }

        // Use this when a component may already exist and should be overwritten.
        template <typename Component, typename... Args>
        Component &emplace_or_replace(Entity entity, Args &&...args)
        {
            require_valid(entity);
            auto &components = storage<Component>().components;
            auto [it, inserted] = components.try_emplace(entity, std::forward<Args>(args)...);
            if (!inserted)
                it->second = Component(std::forward<Args>(args)...);
            return it->second;
        }

        template <typename Component>
        bool has(Entity entity) const
        {
            const auto *pool = find_storage<Component>();
            return valid(entity) && pool != nullptr && pool->components.contains(entity);
        }

        template <typename Component>
        Component &get(Entity entity)
        {
            require_valid(entity);
            return storage<Component>().components.at(entity);
        }

        template <typename Component>
        const Component &get(Entity entity) const
        {
            require_valid(entity);
            const auto *pool = find_storage<Component>();
            if (pool == nullptr)
                throw std::out_of_range("Entity does not have this component");
            return pool->components.at(entity);
        }

        template <typename Component>
        Component *try_get(Entity entity)
        {
            if (!has<Component>(entity))
                return nullptr;
            return &storage<Component>().components.at(entity);
        }

        template <typename Component>
        void remove(Entity entity)
        {
            if (auto *pool = find_storage<Component>())
                pool->components.erase(entity);
        }

        // Returns entities that have every listed component. Systems normally
        // use this to iterate only the entities relevant to their work.
        template <typename First, typename... Rest>
        std::vector<Entity> view() const
        {
            std::vector<Entity> result;
            const auto *pool = find_storage<First>();
            if (pool == nullptr)
                return result;

            result.reserve(pool->components.size());
            for (const auto &[entity, component] : pool->components)
            {
                if (valid(entity) && (has<Rest>(entity) && ...))
                    result.push_back(entity);
            }
            return result;
        }

        std::size_t entity_count() const { return m_alive.size(); }

    private:
        template <typename Component>
        Storage<Component> &storage()
        {
            const std::type_index key(typeid(Component));
            auto it = m_storages.find(key);
            if (it == m_storages.end())
                it = m_storages.emplace(key, std::make_unique<Storage<Component>>()).first;
            return *static_cast<Storage<Component> *>(it->second.get());
        }

        template <typename Component>
        const Storage<Component> *find_storage() const
        {
            const auto it = m_storages.find(std::type_index(typeid(Component)));
            return it == m_storages.end() ? nullptr : static_cast<const Storage<Component> *>(it->second.get());
        }

        template <typename Component>
        Storage<Component> *find_storage()
        {
            const auto it = m_storages.find(std::type_index(typeid(Component)));
            return it == m_storages.end() ? nullptr : static_cast<Storage<Component> *>(it->second.get());
        }

        void require_valid(Entity entity) const
        {
            if (!valid(entity))
                throw std::out_of_range("ECS entity is not alive");
        }

        Entity m_nextEntity = 0;
        std::unordered_set<Entity> m_alive;
        std::unordered_map<std::type_index, std::unique_ptr<StorageBase>> m_storages;
    };
}
