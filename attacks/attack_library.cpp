#include "attack_library.h"
#include "json.h"
#include <algorithm>
#include <fstream>
#include <stdexcept>
#include <vector>

namespace Attacks
{
    namespace
    {
        std::string safe_name(std::string name)
        {
            for (char &character : name)
                if (std::string("/\\<>:\"|?*").find(character) != std::string::npos)
                    character = '_';
            while (!name.empty() && (name.back() == '.' || name.back() == ' '))
                name.pop_back();
            return name.empty() ? "New Attack" : name;
        }

        glm::vec4 read_color(const json &data, glm::vec4 fallback)
        {
            const auto found = data.find("tint");
            if (found == data.end() || !found->is_array() || found->size() < 4)
                return fallback;
            return {(*found)[0].get<float>(), (*found)[1].get<float>(),
                    (*found)[2].get<float>(), (*found)[3].get<float>()};
        }
    }

    void Library::load(const std::filesystem::path &directory)
    {
        m_directory = directory;
        m_items.clear();
        std::error_code error;
        std::filesystem::create_directories(directory, error);
        if (error || !std::filesystem::exists(directory))
            return;

        std::vector<std::filesystem::path> files;
        for (const auto &entry : std::filesystem::directory_iterator(directory, error))
        {
            if (error)
                break;
            if (entry.is_regular_file() && entry.path().extension() == ".json")
                files.push_back(entry.path());
        }
        std::sort(files.begin(), files.end());
        for (const auto &path : files)
        {
            try
            {
                std::ifstream file(path);
                const json data = json::parse(file);
                Definition attack;
                attack.name = data.value("name", path.stem().string());
                attack.projectileCount = std::clamp(data.value("projectileCount", attack.projectileCount), 1, 32);
                attack.spreadDegrees = std::clamp(data.value("spreadDegrees", attack.spreadDegrees), 0.0f, 360.0f);
                attack.projectileSpeed = std::max(0.0f, data.value("projectileSpeed", attack.projectileSpeed));
                attack.damage = std::max(0.0f, data.value("damage", attack.damage));
                attack.hitboxScale = std::max(0.01f, data.value("hitboxScale", attack.hitboxScale));
                attack.projectileSize = std::max(1.0f, data.value("projectileSize", attack.projectileSize));
                if (const auto offset = data.find("spawnOffset"); offset != data.end() && offset->is_array() && offset->size() >= 3)
                    attack.spawnOffset = {(*offset)[0].get<float>(), (*offset)[1].get<float>(), (*offset)[2].get<float>()};
                attack.cooldown = std::max(0.05f, data.value("cooldown", attack.cooldown));
                attack.lifetime = std::max(0.05f, data.value("lifetime", attack.lifetime));
                attack.tint = read_color(data, attack.tint);
                attack.spriteAssetId = data.value("spriteAssetId", std::string{});
                attack.impactVfx = data.value("impactVfx", std::string{});
                m_items.insert_or_assign(attack.name, std::move(attack));
            }
            catch (const std::exception &)
            {
                // A broken attack file should not prevent the project opening.
            }
        }
    }

    bool Library::save(const Definition &attack, std::string &error)
    {
        if (m_directory.empty())
        {
            error = "The attack library has no project directory.";
            return false;
        }
        Definition normalized = attack;
        normalized.name = safe_name(normalized.name);
        const std::filesystem::path path = m_directory / (normalized.name + ".json");
        const json data = {
            {"name", normalized.name},
            {"projectileCount", std::clamp(normalized.projectileCount, 1, 32)},
            {"spreadDegrees", std::clamp(normalized.spreadDegrees, 0.0f, 360.0f)},
            {"projectileSpeed", std::max(0.0f, normalized.projectileSpeed)},
            {"damage", std::max(0.0f, normalized.damage)},
            {"hitboxScale", std::max(0.01f, normalized.hitboxScale)},
            {"projectileSize", std::max(1.0f, normalized.projectileSize)},
            {"spawnOffset", {normalized.spawnOffset.x, normalized.spawnOffset.y, normalized.spawnOffset.z}},
            {"cooldown", std::max(0.05f, normalized.cooldown)},
            {"lifetime", std::max(0.05f, normalized.lifetime)},
            {"tint", {normalized.tint.r, normalized.tint.g, normalized.tint.b, normalized.tint.a}},
            {"spriteAssetId", normalized.spriteAssetId},
            {"impactVfx", normalized.impactVfx}};
        try
        {
            std::filesystem::create_directories(m_directory);
            const std::filesystem::path temporary = path.string() + ".tmp";
            {
                std::ofstream file(temporary, std::ios::trunc);
                if (!file.is_open())
                    throw std::runtime_error("Could not write " + temporary.string());
                file << data.dump(4);
            }
            std::error_code renameError;
            std::filesystem::rename(temporary, path, renameError);
            if (renameError)
            {
                std::filesystem::remove(path, renameError);
                renameError.clear();
                std::filesystem::rename(temporary, path, renameError);
            }
            if (renameError)
                throw std::runtime_error("Could not save " + path.string());
            m_items.insert_or_assign(normalized.name, std::move(normalized));
            error.clear();
            return true;
        }
        catch (const std::exception &exception)
        {
            error = exception.what();
            return false;
        }
    }

    bool Library::erase(const std::string &name, std::string &error)
    {
        const auto found = m_items.find(name);
        if (found == m_items.end())
        {
            error = "Attack was not found.";
            return false;
        }
        std::error_code removeError;
        std::filesystem::remove(m_directory / (safe_name(name) + ".json"), removeError);
        if (removeError)
        {
            error = removeError.message();
            return false;
        }
        m_items.erase(found);
        error.clear();
        return true;
    }

    const Definition *Library::find(const std::string &name) const
    {
        const auto found = m_items.find(name);
        return found == m_items.end() ? nullptr : &found->second;
    }

    Definition *Library::find(const std::string &name)
    {
        const auto found = m_items.find(name);
        return found == m_items.end() ? nullptr : &found->second;
    }
}
