
#include "sprite_renderer.h"
#include "resource_manager.h"
#include "platform.h"
#include "logger.h"
#include <imgui.h>

extern SpriteRenderer *renderer;

void pacing(GameObject &object)
{
    if (object._position.x <= object._og_position.x - object.pacing_perimeter)
    {
        object._position.x = object._og_position.x - object.pacing_perimeter;
        object.flipped = !object.flipped;
        object._velocity.x *= -1;
    }

    if (object._position.x >= object._og_position.x + object.pacing_perimeter)
    {
        object._position.x = object._og_position.x + object.pacing_perimeter;
        object.flipped = !object.flipped;
        object._velocity.x *= -1;
    }
}

void Platformer::play(float deltaTime, PlayerController controller)
{
    Logger::log(std::to_string(deltaTime));

    for (auto &object : objects)
    {
        Texture2D texture = ResourceManager::getTexture(object->texture.c_str());

        for (auto &object2 : objects)
        {
            if (!collision(*object, *object2) && object->ground_plane != 400.0f)
            {
                object->ground_plane = 400.0f;
                object->falling = true;
            }

            if (object->controllable && object2->collision && object != object2)
            {
                check_ground_collision(*object, *object2);
            }
        }

        if (object->controllable)
        {
            if (controller.launched && !object->jumped)
            {
                object->jumped = true;
                object->falling = false;
                object->ground_plane = 400.0f;
                time_of_jump = glfwGetTime();
            }

            if (object->jumped && !object->falling)
            {
                if (controller.launched &&
                    time_of_jump.has_value() &&
                    glfwGetTime() - time_of_jump.value() < 0.4f)
                {
                    object->_velocity.y = -300.0f;
                }
                else
                {
                    object->falling = true;
                    object->_velocity.y = 350.0f;
                    time_of_jump.reset();
                }
            }

            if (object->falling)
            {
                object->_velocity.y = 350.0f;
            }

            if (controller.p1_forward)
            {
                object->_velocity.x = 150.0f;
                object->flipped = true;
            }
            else if (controller.p1_backward)
            {
                object->_velocity.x = -150.0f;
                object->flipped = false;
            }
            else
            {
                object->_velocity.x = object->_og_velocity.x;
            }
        }

        if (object->pacing)
        {
            pacing(*object);
        }

        object->_position += object->_velocity * deltaTime;

        if (object->gravity && object->_position.y >= object->ground_plane)
        {
            object->_position.y = object->ground_plane;
            object->_velocity.y = 0.0f;

            object->jumped = false;
            object->falling = false;
        }

        renderer->DrawSprite(texture, *object);
    }
}
