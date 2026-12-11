#pragma once

#include "vfx_preset.h"
#include <filesystem>
#include <map>
#include <string>

namespace VFX
{
    class Library
    {
    public:
        void load(const std::filesystem::path &directory,
                  const std::filesystem::path &shaderTemplate = {});
        bool save(const Preset &preset, std::string &error);
        const Preset *find(const std::string &name) const;
        const std::string &default_shader_source() const { return m_defaultShaderSource; }
        const std::map<std::string, Preset> &presets() const { return m_presets; }
        const std::filesystem::path &directory() const { return m_directory; }

    private:
        std::filesystem::path m_directory;
        std::map<std::string, Preset> m_presets;
        std::string m_defaultShaderSource;
    };
}
