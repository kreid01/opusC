#include <GLFW/glfw3.h>

#include "enums.h"
#include "object.h"

class InputHandler
{
public:
    static void processInput(GLFWwindow *window, Enums::Game game, PlayerController *controller)
    {
        if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
            glfwSetWindowShouldClose(window, true);

        if (game == Enums::Game::Pong)
        {
            if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS)
            {
                controller->p1_move(true);
                return;
            }

            if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS)
            {
                controller->p1_move(false);
                return;
            }

            if (glfwGetKey(window, GLFW_KEY_UP) == GLFW_PRESS)
            {
                controller->p2_move(true);
                return;
            }

            if (glfwGetKey(window, GLFW_KEY_DOWN) == GLFW_PRESS)
            {
                controller->p2_move(false);
                return;
            }
        }
        else if (game == Enums::Game::Breakout || game == Enums::Game::Platform)
        {
            bool pressed = false;

            if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS)
            {
                controller->p1_move(true);
                pressed = true;
            }

            if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS)
            {
                controller->p1_move(false);
                pressed = true;
            }

            if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS)
            {
                controller->fire();
                pressed = true;
            }
            else
            {
                controller->fall();
            }

            if (pressed)
            {
                return;
            }
        }
        else if (game == Enums::Game::Flappy)
        {
            if (glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS)
            {
                controller->p1_move(true);
                return;
            }
        }

        controller->clear_move();
    }
};