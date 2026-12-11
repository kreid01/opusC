#pragma once

#include <GLFW/glfw3.h>

class Maker3D;
class Maker2D;
class Scenes;
namespace ECS { class PreviewRuntime; }
namespace VFX { class Library; }
namespace Attacks { class Library; }

namespace EditorUI
{
    void initialize(GLFWwindow *window);
    void shutdown();
    void begin_frame();
    void draw(Maker3D &maker3d, Maker2D &maker2d, Scenes &scenes,
              ECS::PreviewRuntime &previewRuntime, VFX::Library &vfxLibrary,
              Attacks::Library &attackLibrary);
    void draw_fps();
    void end_frame();
}
