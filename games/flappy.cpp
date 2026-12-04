#include "sprite_renderer.h"
#include "resource_manager.h"
#include "flappy.h"

SpriteRenderer *renderer = nullptr;

void FlappyBird::play(float deltaTime, PlayerController controller)
{
    for (auto &object : objects)
    {
        Texture2D texture = ResourceManager::getTexture(object->texture.c_str());

        if (object->repeating == true && object->_position.x <= object->_og_position.x - 800.0f)
        {
            object->_position = object->_og_position;
        }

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
            repeat._position.x = object->_position.x + 800.0f;
            renderer->DrawSprite(texture, repeat);
        }
    }
}