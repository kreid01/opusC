#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include "input_system.h"
#include "components.h"

namespace ECS
{
    World::System make_keyboard_input_system(GLFWwindow *window)
    {
        return [window](Registry &registry, float)
        {
            if (window == nullptr)
                return;

            for (Entity entity : registry.view<KeyboardInput>())
            {
                KeyboardInput &input = registry.get<KeyboardInput>(entity);
                for (KeyState &key : input.keys)
                {
                    const bool wasDown = key.down;
                    key.down = glfwGetKey(window, key.keyCode) == GLFW_PRESS;
                    key.pressed = key.down && !wasDown;
                    key.released = !key.down && wasDown;
                }
            }
        };
    }
}
