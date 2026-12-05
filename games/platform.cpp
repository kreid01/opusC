#include "sprite_renderer.h"
#include "resource_manager.h"
#include "platform.h"
#include <imgui.h>

extern SpriteRenderer *renderer;

void Platformer::play(float deltaTime, PlayerController controller)
{
    for (auto &object : objects)
    {
        Texture2D texture = ResourceManager::getTexture(object->texture.c_str());

        if (object->gravity && object->_position.y < 500.0f)
        {
            object->_velocity.y = 200.f;
        }
        else
        {
            object->_velocity.y = 0.0f;
        }

        if (object->controllable)
        {
            if (controller.launched)
            {
                object->_velocity.y = -200.f;
                time_of_jump = glfwGetTime();
            }

            if (controller.p1_forward)
            {
                object->_velocity.x = 150.0f;
            }
            else if (controller.p1_backward)
            {
                object->_velocity.x = -150.0f;
            }
            else
            {
                object->_velocity.x = object->_og_velocity.x;
            }
        }

        if (time_of_jump.has_value() && glfwGetTime() - time_of_jump.value() > 0.3f && object->controllable)
        {
            object->_velocity = object->_og_velocity;
            time_of_jump.reset();
        }

        object->_position += object->_velocity * deltaTime;

        renderer->DrawSprite(texture, *object);
    }
}