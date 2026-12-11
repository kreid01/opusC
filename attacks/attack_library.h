#pragma once

#include <glm/glm.hpp>
#include <filesystem>
#include <map>
#include <string>

namespace Attacks
{
    struct Definition
    {
        std::string name = "New Attack";
        int projectileCount = 4;
        float spreadDegrees = 60.0f;
        float projectileSpeed = 320.0f;
        float damage = 1.0f;
        float hitboxScale = 0.25f;
        float projectileSize = 24.0f;
        // Offset from the enemy's center in its local space.
        glm::vec3 spawnOffset{0.0f};
        float cooldown = 1.5f;
        float lifetime = 3.0f;
        glm::vec4 tint{1.0f, 0.35f, 0.15f, 1.0f};
        std::string spriteAssetId;
        std::string impactVfx;
    };

    class Library
    {
    public:
        void load(const std::filesystem::path &directory);
        bool save(const Definition &attack, std::string &error);
        bool erase(const std::string &name, std::string &error);
        const Definition *find(const std::string &name) const;
        Definition *find(const std::string &name);
        const std::map<std::string, Definition> &items() const { return m_items; }
        const std::filesystem::path &directory() const { return m_directory; }

    private:
        std::filesystem::path m_directory;
        std::map<std::string, Definition> m_items;
    };
}
