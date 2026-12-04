#include "sprite_renderer.h"
#include "resource_manager.h"
#include "flappy.h"

SpriteRenderer *renderer = nullptr;

void FlappyBird::play(float deltaTime, PlayerController controller)
{
    for (auto &object : objects)
    {
        Texture2D texture = ResourceManager::getTexture(object->texture.c_str());

        if (controller.p1_forward && object->controllable)
        {
            object->_velocity = glm::vec3(0.0f, -200.0f, 0.0f);
            time_of_jump = glfwGetTime();
        }

        if (time_of_jump.has_value() && glfwGetTime() - time_of_jump.value() > 0.3f && object->controllable)
        {
            object->_velocity = object->_og_velocity;
            time_of_jump.reset();
        }

        object->_position += object->_velocity * deltaTime;

        renderer->DrawSprite(texture, *object);

        if (object->repeating == true)
        {
            GameObject repeat(*object);
            repeat._position.x = object->_position.x + object->repeat_threshold;
            renderer->DrawSprite(texture, repeat);
        }

        if ((object->repeating == true || object->procedural == true) && object->_position.x <= object->_og_position.x - object->repeat_threshold)
        {
            object->_position = object->_og_position;

            if (object->procedural)
            {
                object->_position.y = object->_og_position.y + random_number(-100, 100);
            }
        }

        if (object->mirrored)
        {
            GameObject mirror(*object);
            mirror._position.y -= 400.0f;
            mirror.rotate = 180.0f;
            renderer->DrawSprite(texture, mirror);
        }
    }
}