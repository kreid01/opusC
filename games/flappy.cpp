#include "sprite_renderer.h"
#include "resource_manager.h"
#include "flappy.h"
#include <imgui.h>

SpriteRenderer *renderer = nullptr;

void render_score(int score)
{
    ImGui::SetNextWindowPos(ImVec2(10, 10));
    ImGui::SetNextWindowSize(ImVec2(200, 60));

    ImGui::Begin("Score",
                 nullptr,
                 ImGuiWindowFlags_NoDecoration |
                     ImGuiWindowFlags_NoBackground |
                     ImGuiWindowFlags_NoInputs);

    ImGui::SetWindowFontScale(2.0f);
    ImGui::Text("Score: %d", score);
    ImGui::End();
}

void FlappyBird::reset()
{

    ImGui::Begin("Game Over");
    if (ImGui::Button("Reset"))
    {
        game_over = false;
        score = 0;
        reset_objects(&objects);
    }
    ImGui::End();
}

void FlappyBird::play(float deltaTime, PlayerController controller)
{
    render_score(score);

    if (game_over)
    {
        reset();
        return;
    }

    for (auto &object : objects)
    {
        if (object->controllable && object->_position.y > 600.0f)
        {
            game_over = true;
        }

        for (auto &object2 : objects)
        {
            if (object->controllable && object2->collision && object != object2)
            {
                if (pass_through(*object, *object2))
                {
                    score += 1;
                };

                if (collision(*object, *object2))
                {
                    game_over = true;
                }

                if (object2->mirrored)
                {
                    GameObject mirror(*object2);
                    mirror._position.y -= 400.0f;

                    if (collision(*object, mirror))
                    {
                        game_over = true;
                    }
                }
            }
        }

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
            object->passed = false;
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