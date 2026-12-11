#pragma once

#include <glm/glm.hpp>
#include <string>

namespace VFX
{
    enum class EffectType
    {
        SparkBurst,
        EnergyRing,
        Flame,
        ArcaneOrb
    };

    const char *effect_type_name(EffectType type);
    EffectType effect_type_from_name(const std::string &name);

    struct Preset
    {
        std::string name = "New Effect";
        EffectType type = EffectType::SparkBurst;
        glm::vec4 primaryColor{1.0f, 0.55f, 0.12f, 1.0f};
        glm::vec4 secondaryColor{1.0f, 0.95f, 0.3f, 1.0f};
        float speed = 1.0f;
        float intensity = 1.0f;
        float size = 1.0f;
        float particleCount = 12.0f;
        // GLSL fragment shader using the common VFX uniforms documented in the editor.
        std::string shaderSource;
    };
}
