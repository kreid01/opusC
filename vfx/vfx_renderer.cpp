#include <glad/glad.h>
#include "vfx_renderer.h"
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>

namespace VFX
{
    Renderer::Renderer(Shader &shader) : shader(shader)
    {
        init_render_data();
    }

    Renderer::~Renderer()
    {
        for (const auto &[key, customShader] : customShaders)
        {
            (void)key;
            glDeleteProgram(static_cast<GLuint>(customShader->get_id()));
        }
        if (quadVBO != 0)
            glDeleteBuffers(1, &quadVBO);
        if (quadVAO != 0)
            glDeleteVertexArrays(1, &quadVAO);
    }

    void Renderer::init_render_data()
    {
        const float vertices[] = {
            0.0f, 1.0f, 0.0f, 1.0f,
            1.0f, 0.0f, 1.0f, 0.0f,
            0.0f, 0.0f, 0.0f, 0.0f,
            0.0f, 1.0f, 0.0f, 1.0f,
            1.0f, 1.0f, 1.0f, 1.0f,
            1.0f, 0.0f, 1.0f, 0.0f};

        glGenVertexArrays(1, &quadVAO);
        glGenBuffers(1, &quadVBO);
        glBindBuffer(GL_ARRAY_BUFFER, quadVBO);
        glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
        glBindVertexArray(quadVAO);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, 4 * sizeof(float), nullptr);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glBindVertexArray(0);
    }

    void Renderer::draw(const glm::mat4 &projection, const GameObject &object,
                        const Preset &preset, float timeSeconds)
    {
        glm::mat4 model(1.0f);
        model = glm::translate(model, object._position);
        model = glm::translate(model, glm::vec3(object._scale.x * 0.5f, object._scale.y * 0.5f, 0.0f));
        model = glm::rotate(model, glm::radians(object.rotate), glm::vec3(0.0f, 0.0f, 1.0f));
        model = glm::translate(model, glm::vec3(-object._scale.x * 0.5f, -object._scale.y * 0.5f, 0.0f));
        model = glm::scale(model, glm::vec3(object._scale.x, object._scale.y, 1.0f));
        draw_quad(projection, model, preset, timeSeconds, shader_for(preset));
    }

    void Renderer::draw_preview(const Preset &preset, float timeSeconds, int width, int height)
    {
        if (width <= 0 || height <= 0)
            return;
        const glm::mat4 projection = glm::ortho(0.0f, static_cast<float>(width),
                                                static_cast<float>(height), 0.0f, -1.0f, 1.0f);
        const float side = static_cast<float>(std::min(width, height)) * 0.76f * preset.size;
        glm::mat4 model(1.0f);
        model = glm::translate(model, glm::vec3((width - side) * 0.5f, (height - side) * 0.5f, 0.0f));
        model = glm::scale(model, glm::vec3(side, side, 1.0f));
        draw_quad(projection, model, preset, timeSeconds, shader_for(preset));
    }

    void Renderer::draw_billboard(const glm::mat4 &viewProjection, const GameObject &object,
                                  const Preset &preset, float timeSeconds,
                                  const glm::vec3 &cameraRight, const glm::vec3 &cameraUp)
    {
        const glm::vec3 right = glm::normalize(cameraRight);
        const glm::vec3 up = glm::normalize(cameraUp);
        const glm::vec3 width = right * std::abs(object._scale.x);
        const glm::vec3 height = up * std::abs(object._scale.y);
        const glm::vec3 lowerLeft = object._position - width * 0.5f - height * 0.5f;
        glm::mat4 model(1.0f);
        model[0] = glm::vec4(width, 0.0f);
        model[1] = glm::vec4(height, 0.0f);
        model[2] = glm::vec4(glm::normalize(glm::cross(right, up)), 0.0f);
        model[3] = glm::vec4(lowerLeft, 1.0f);

        GLboolean depthWrites = GL_TRUE;
        glGetBooleanv(GL_DEPTH_WRITEMASK, &depthWrites);
        glDepthMask(GL_FALSE);
        draw_quad(viewProjection, model, preset, timeSeconds, shader_for(preset));
        glDepthMask(depthWrites);
    }

    namespace
    {
        unsigned int compile_stage(GLenum type, const std::string &source, std::string &error)
        {
            const GLuint shader = glCreateShader(type);
            const char *text = source.c_str();
            glShaderSource(shader, 1, &text, nullptr);
            glCompileShader(shader);
            GLint success = GL_FALSE;
            glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
            if (success == GL_TRUE)
                return shader;

            GLint length = 0;
            glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &length);
            std::string log(static_cast<size_t>(std::max(1, length)), '\0');
            glGetShaderInfoLog(shader, length, nullptr, log.data());
            glDeleteShader(shader);
            error = std::move(log);
            return 0;
        }

        const char *vertexSource = R"GLSL(#version 330 core
layout(location = 0) in vec4 vertex;
out vec2 UV;
uniform mat4 model;
uniform mat4 projection;
void main() { UV = vertex.zw; gl_Position = projection * model * vec4(vertex.xy, 0.0, 1.0); }
)GLSL";
    }

    bool Renderer::set_custom_shader(const std::string &key, const std::string &source,
                                     std::string &error)
    {
        if (source.empty())
        {
            error = "Fragment shader source is empty.";
            return false;
        }
        if (compiledSources[key] == source && customShaders.contains(key))
        {
            error.clear();
            return true;
        }
        if (failedSources[key] == source)
        {
            error = shaderErrors[key];
            return false;
        }

        std::string compileError;
        const GLuint vertex = compile_stage(GL_VERTEX_SHADER, vertexSource, compileError);
        if (vertex == 0)
        {
            failedSources[key] = source;
            shaderErrors[key] = "Vertex shader: " + compileError;
            error = shaderErrors[key];
            return false;
        }
        const GLuint fragment = compile_stage(GL_FRAGMENT_SHADER, source, compileError);
        if (fragment == 0)
        {
            glDeleteShader(vertex);
            failedSources[key] = source;
            shaderErrors[key] = "Fragment shader: " + compileError;
            error = shaderErrors[key];
            return false;
        }

        const GLuint program = glCreateProgram();
        glAttachShader(program, vertex);
        glAttachShader(program, fragment);
        glLinkProgram(program);
        glDeleteShader(vertex);
        glDeleteShader(fragment);
        GLint linked = GL_FALSE;
        glGetProgramiv(program, GL_LINK_STATUS, &linked);
        if (linked != GL_TRUE)
        {
            GLint length = 0;
            glGetProgramiv(program, GL_INFO_LOG_LENGTH, &length);
            std::string log(static_cast<size_t>(std::max(1, length)), '\0');
            glGetProgramInfoLog(program, length, nullptr, log.data());
            glDeleteProgram(program);
            failedSources[key] = source;
            shaderErrors[key] = "Shader link error: " + log;
            error = shaderErrors[key];
            return false;
        }

        const auto old = customShaders.find(key);
        if (old != customShaders.end())
            glDeleteProgram(static_cast<GLuint>(old->second->get_id()));
        customShaders.insert_or_assign(key, std::make_unique<Shader>(program, "vfx_" + key));
        compiledSources[key] = source;
        failedSources.erase(key);
        shaderErrors.erase(key);
        error.clear();
        return true;
    }

    const std::string &Renderer::shader_error(const std::string &key) const
    {
        static const std::string noError;
        const auto error = shaderErrors.find(key);
        return error == shaderErrors.end() ? noError : error->second;
    }

    Shader &Renderer::shader_for(const Preset &preset)
    {
        if (!preset.shaderSource.empty())
        {
            std::string ignoredError;
            set_custom_shader(preset.name, preset.shaderSource, ignoredError);
            const auto custom = customShaders.find(preset.name);
            if (custom != customShaders.end())
                return *custom->second;
        }
        return shader;
    }

    void Renderer::draw_quad(const glm::mat4 &projection, const glm::mat4 &model,
                             const Preset &preset, float timeSeconds, Shader &activeShader)
    {
        activeShader.use();
        activeShader.setMatrix4("projection", projection);
        activeShader.setMatrix4("model", model);
        activeShader.setInteger("effectType", static_cast<int>(preset.type));
        activeShader.setFloat("timeSeconds", timeSeconds);
        activeShader.setFloat("speed", preset.speed);
        activeShader.setFloat("intensity", preset.intensity);
        activeShader.setFloat("particleCount", preset.particleCount);
        activeShader.setVector4f("primaryColor", preset.primaryColor);
        activeShader.setVector4f("secondaryColor", preset.secondaryColor);

        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        glBindVertexArray(quadVAO);
        glDrawArrays(GL_TRIANGLES, 0, 6);
        glBindVertexArray(0);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    }
}
