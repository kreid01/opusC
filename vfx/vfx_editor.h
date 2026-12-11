#pragma once

#include "vfx_library.h"
#include "vfx_renderer.h"
#include <glm/glm.hpp>
#include <memory>
#include <string>

class Maker2D;
class Maker3D;

namespace VFX
{
    class Editor
    {
    public:
        void draw(Library &library, Maker2D &maker2d, Maker3D &maker3d,
                  bool is2DMode, bool canEdit);
        void shutdown();

    private:
        Preset m_current;
        std::string m_status;
        std::string m_shaderError;
        std::unique_ptr<Renderer> m_renderer;
        unsigned int m_framebuffer = 0;
        unsigned int m_previewTexture = 0;
        int m_previewWidth = 512;
        int m_previewHeight = 288;
        float m_elapsed = 0.0f;
        bool m_initialized = false;

        bool ensure_preview();
        void render_preview();
    };
}
