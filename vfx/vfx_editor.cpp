#include <glad/glad.h>
#include "vfx_editor.h"
#include "maker2d.h"
#include "maker3d.h"
#include "resource_manager.h"
#include "imgui.h"
#include "misc/cpp/imgui_stdlib.h"
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>

namespace VFX
{
    bool Editor::ensure_preview()
    {
        if (m_initialized)
            return true;

        glGenFramebuffers(1, &m_framebuffer);
        glGenTextures(1, &m_previewTexture);
        glBindTexture(GL_TEXTURE_2D, m_previewTexture);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, m_previewWidth, m_previewHeight,
                     0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glBindFramebuffer(GL_FRAMEBUFFER, m_framebuffer);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D,
                               m_previewTexture, 0);
        const bool complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        m_initialized = complete;
        return complete;
    }

    void Editor::render_preview()
    {
        if (!ensure_preview())
            return;

        GLint oldFramebuffer = 0;
        GLint oldViewport[4]{};
        glGetIntegerv(GL_FRAMEBUFFER_BINDING, &oldFramebuffer);
        glGetIntegerv(GL_VIEWPORT, oldViewport);
        glBindFramebuffer(GL_FRAMEBUFFER, m_framebuffer);
        glViewport(0, 0, m_previewWidth, m_previewHeight);
        glClearColor(0.055f, 0.06f, 0.07f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        if (!m_renderer)
            m_renderer = std::make_unique<Renderer>(ResourceManager::getShader("vfx"));
        m_renderer->draw_preview(m_current, m_elapsed, m_previewWidth, m_previewHeight);
        m_shaderError = m_renderer->shader_error(m_current.name);
        glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(oldFramebuffer));
        glViewport(oldViewport[0], oldViewport[1], oldViewport[2], oldViewport[3]);
    }

    void Editor::draw(Library &library, Maker2D &maker2d, Maker3D &maker3d,
                      bool is2DMode, bool canEdit)
    {
        m_elapsed += ImGui::GetIO().DeltaTime;
        if (m_current.shaderSource.empty())
            m_current.shaderSource = library.default_shader_source();
        if (!ImGui::Begin("VFX Editor"))
        {
            ImGui::End();
            return;
        }

        ImGui::TextDisabled("Build a procedural effect, preview it live, then save it as a project preset.");
        ImGui::BeginDisabled(!canEdit);
        if (ImGui::Button("New Effect"))
        {
            m_current = Preset{};
            m_status.clear();
        }
        ImGui::SameLine();
        const char *selectedName = library.find(m_current.name) ? m_current.name.c_str() : "Choose saved effect";
        if (ImGui::BeginCombo("Saved Effects", selectedName))
        {
            for (const auto &[name, preset] : library.presets())
            {
                const bool selected = name == m_current.name;
                if (ImGui::Selectable(name.c_str(), selected))
                {
                    m_current = preset;
                    m_status.clear();
                }
            }
            ImGui::EndCombo();
        }

        ImGui::SetNextItemWidth(240.0f);
        ImGui::InputText("Name", &m_current.name);
        const char *types[] = {"Spark Burst", "Energy Ring", "Flame", "Arcane Orb"};
        int type = static_cast<int>(m_current.type);
        if (ImGui::Combo("Effect Type", &type, types, IM_ARRAYSIZE(types)))
            m_current.type = static_cast<EffectType>(std::clamp(type, 0, 3));
        ImGui::ColorEdit4("Primary Color", &m_current.primaryColor.x);
        ImGui::ColorEdit4("Secondary Color", &m_current.secondaryColor.x);
        ImGui::SliderFloat("Speed", &m_current.speed, 0.0f, 5.0f, "%.2f");
        ImGui::SliderFloat("Intensity", &m_current.intensity, 0.0f, 3.0f, "%.2f");
        ImGui::SliderFloat("Size", &m_current.size, 0.2f, 3.0f, "%.2f");
        ImGui::SliderFloat("Detail", &m_current.particleCount, 3.0f, 48.0f, "%.0f");

        ImGui::SeparatorText("Fragment Shader (GLSL)");
        ImGui::TextWrapped("Uniforms: UV, timeSeconds, speed, intensity, particleCount, effectType, primaryColor, secondaryColor. Output your effect through FragColor.");
        ImGui::InputTextMultiline("##VFXFragmentShader", &m_current.shaderSource,
                                  ImVec2(-1.0f, 240.0f), ImGuiInputTextFlags_AllowTabInput);

        ImGui::SeparatorText("Live Preview");
        render_preview();
        if (m_initialized)
        {
            const float width = std::max(120.0f, ImGui::GetContentRegionAvail().x);
            const float height = width * static_cast<float>(m_previewHeight) / m_previewWidth;
            ImGui::Image((ImTextureID)(intptr_t)m_previewTexture, ImVec2(width, height),
                         ImVec2(0, 1), ImVec2(1, 0));
        }
        else
            ImGui::TextDisabled("Could not create the preview surface.");
        if (!m_shaderError.empty())
        {
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.35f, 0.32f, 1.0f));
            ImGui::TextWrapped("Shader compile error (showing last valid preview): %s", m_shaderError.c_str());
            ImGui::PopStyleColor();
        }

        if (ImGui::Button("Save Effect"))
        {
            std::string error;
            if (library.save(m_current, error))
                m_status = "Saved to " + library.directory().string();
            else
                m_status = error;
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(!is2DMode || !m_shaderError.empty());
        if (ImGui::Button("Add to 2D Scene"))
        {
            std::string error;
            if (library.save(m_current, error))
            {
                maker2d.add_vfx_instance(m_current, maker2d.cameraPosition);
                m_status = "Saved preset and added effect emitter to the current scene.";
            }
            else
                m_status = error;
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(is2DMode || !m_shaderError.empty());
        if (ImGui::Button("Add to 3D Scene"))
        {
            std::string error;
            if (library.save(m_current, error))
            {
                const glm::vec3 forward(std::cos(maker3d.verticalAngle) * std::sin(maker3d.horizontalAngle),
                                        std::sin(maker3d.verticalAngle),
                                        std::cos(maker3d.verticalAngle) * std::cos(maker3d.horizontalAngle));
                maker3d.add_vfx_instance(m_current, maker3d.position + forward * 5.0f);
                m_status = "Saved preset and added camera-facing emitter to the current scene.";
            }
            else
                m_status = error;
        }
        ImGui::EndDisabled();
        if (!m_status.empty())
            ImGui::TextWrapped("%s", m_status.c_str());
        ImGui::EndDisabled();
        ImGui::End();
    }

    void Editor::shutdown()
    {
        m_renderer.reset();
        if (m_previewTexture != 0)
            glDeleteTextures(1, &m_previewTexture);
        if (m_framebuffer != 0)
            glDeleteFramebuffers(1, &m_framebuffer);
        m_previewTexture = 0;
        m_framebuffer = 0;
        m_initialized = false;
    }
}
