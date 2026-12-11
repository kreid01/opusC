#include "vfx_library.h"
#include "json.h"
#include <algorithm>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <vector>

namespace VFX
{
    const char *effect_type_name(EffectType type)
    {
        switch (type)
        {
        case EffectType::SparkBurst: return "Spark Burst";
        case EffectType::EnergyRing: return "Energy Ring";
        case EffectType::Flame: return "Flame";
        case EffectType::ArcaneOrb: return "Arcane Orb";
        }
        return "Spark Burst";
    }

    EffectType effect_type_from_name(const std::string &name)
    {
        if (name == "Energy Ring") return EffectType::EnergyRing;
        if (name == "Flame") return EffectType::Flame;
        if (name == "Arcane Orb") return EffectType::ArcaneOrb;
        return EffectType::SparkBurst;
    }

    namespace
    {
        std::string safe_filename(std::string name)
        {
            for (char &character : name)
                if (std::string("/\\<>:\"|?*").find(character) != std::string::npos)
                    character = '_';
            while (!name.empty() && (name.back() == '.' || name.back() == ' '))
                name.pop_back();
            return name.empty() ? "New Effect" : name;
        }

        glm::vec4 read_color(const json &data, const char *key, glm::vec4 fallback)
        {
            if (!data.contains(key) || !data[key].is_array() || data[key].size() < 4)
                return fallback;
            return {data[key][0].get<float>(), data[key][1].get<float>(),
                    data[key][2].get<float>(), data[key][3].get<float>()};
        }
    }

    void Library::load(const std::filesystem::path &directory,
                       const std::filesystem::path &shaderTemplate)
    {
        m_directory = directory;
        m_presets.clear();
        m_defaultShaderSource.clear();
        if (!shaderTemplate.empty())
        {
            std::ifstream templateFile(shaderTemplate);
            if (templateFile.is_open())
                m_defaultShaderSource.assign(std::istreambuf_iterator<char>(templateFile),
                                             std::istreambuf_iterator<char>());
        }
        std::error_code error;
        if (!std::filesystem::exists(directory, error))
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
                Preset preset;
                preset.name = data.value("name", path.stem().string());
                preset.type = effect_type_from_name(data.value("type", std::string("Spark Burst")));
                preset.primaryColor = read_color(data, "primaryColor", preset.primaryColor);
                preset.secondaryColor = read_color(data, "secondaryColor", preset.secondaryColor);
                preset.speed = data.value("speed", preset.speed);
                preset.intensity = data.value("intensity", preset.intensity);
                preset.size = data.value("size", preset.size);
                preset.particleCount = data.value("particleCount", preset.particleCount);
                preset.shaderSource = data.value("shaderSource", m_defaultShaderSource);
                m_presets.insert_or_assign(preset.name, std::move(preset));
            }
            catch (const std::exception &)
            {
                // Ignore malformed effect files and continue loading the library.
            }
        }
    }

    bool Library::save(const Preset &preset, std::string &error)
    {
        if (m_directory.empty())
        {
            error = "The VFX library has no project directory.";
            return false;
        }

        const std::string fileName = safe_filename(preset.name);
        const std::filesystem::path destination = m_directory / (fileName + ".json");
        json data = {
            {"name", preset.name},
            {"type", effect_type_name(preset.type)},
            {"primaryColor", {preset.primaryColor.r, preset.primaryColor.g, preset.primaryColor.b, preset.primaryColor.a}},
            {"secondaryColor", {preset.secondaryColor.r, preset.secondaryColor.g, preset.secondaryColor.b, preset.secondaryColor.a}},
            {"speed", preset.speed},
            {"intensity", preset.intensity},
            {"size", preset.size},
            {"particleCount", preset.particleCount}};

        data["shaderSource"] = preset.shaderSource;

        try
        {
            std::filesystem::create_directories(m_directory);
            const std::filesystem::path temporary = destination.string() + ".tmp";
            {
                std::ofstream file(temporary, std::ios::trunc);
                if (!file.is_open())
                    throw std::runtime_error("Could not write " + temporary.string());
                file << data.dump(4);
            }
            std::error_code renameError;
            std::filesystem::rename(temporary, destination, renameError);
            if (renameError)
            {
                std::filesystem::remove(destination, renameError);
                renameError.clear();
                std::filesystem::rename(temporary, destination, renameError);
            }
            if (renameError)
                throw std::runtime_error("Could not save " + destination.string());
            m_presets.insert_or_assign(preset.name, preset);
            error.clear();
            return true;
        }
        catch (const std::exception &exception)
        {
            error = exception.what();
            return false;
        }
    }

    const Preset *Library::find(const std::string &name) const
    {
        const auto it = m_presets.find(name);
        return it == m_presets.end() ? nullptr : &it->second;
    }
}
