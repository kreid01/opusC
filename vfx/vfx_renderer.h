#pragma once

#include "shader.h"
#include "object.h"
#include "vfx_preset.h"
#include <glm/glm.hpp>
#include <map>
#include <memory>
#include <string>

namespace VFX
{
    class Renderer
    {
    public:
        explicit Renderer(Shader &shader);
        ~Renderer();

        void draw(const glm::mat4 &projection, const GameObject &object,
                  const Preset &preset, float timeSeconds);
        void draw_billboard(const glm::mat4 &viewProjection, const GameObject &object,
                            const Preset &preset, float timeSeconds,
                            const glm::vec3 &cameraRight, const glm::vec3 &cameraUp);
        void draw_preview(const Preset &preset, float timeSeconds, int width, int height);
        bool set_custom_shader(const std::string &key, const std::string &source, std::string &error);
        const std::string &shader_error(const std::string &key) const;

    private:
        Shader shader;
        std::map<std::string, std::unique_ptr<Shader>> customShaders;
        std::map<std::string, std::string> compiledSources;
        std::map<std::string, std::string> failedSources;
        std::map<std::string, std::string> shaderErrors;
        unsigned int quadVAO = 0;
        unsigned int quadVBO = 0;

        void init_render_data();
        void draw_quad(const glm::mat4 &projection, const glm::mat4 &model,
                       const Preset &preset, float timeSeconds, Shader &activeShader);
        Shader &shader_for(const Preset &preset);
    };
}
