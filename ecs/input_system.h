#pragma once

#include "world.h"

struct GLFWwindow;

namespace ECS
{
    // Polls the bound GLFW key codes on entities with KeyboardInput. Register
    // this once with PreviewRuntime::add_system().
    World::System make_keyboard_input_system(GLFWwindow *window);
}
