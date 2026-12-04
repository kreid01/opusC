#include "shader.h"
#include <glm/gtc/matrix_transform.hpp>
#include "resource_manager.h"
#include "sprite_renderer.h"
#include "object.h"

extern SpriteRenderer *renderer;

class FlappyBird
{
public:
    std::vector<std::unique_ptr<GameObject>> objects;
    std::optional<float> time_of_jump;

    FlappyBird()
    {
        Shader sprite_shader = shader_loader::create_shader_program("../shaders/sprite.vs", "../shaders/sprite.frag", "sprite");

        glm::mat4 projection = glm::ortho(
            0.0f, 800.0f,
            600.0f, 0.0f,
            -1.0f, 1.0f);
        sprite_shader.setInteger("image", 0);
        sprite_shader.setMatrix4("projection", projection);
        renderer = new SpriteRenderer(sprite_shader);

        ResourceManager::loadTexture("../textures/flap.png", true, "flap");
        ResourceManager::loadTexture("../textures/pipe.png", true, "pipe");
        ResourceManager::loadTexture("../textures/bg.jpeg", true, "bg");

        GameObject bird = GameObject(
            glm::vec3(50.0f, 50.0f, 0.0f),
            glm::vec3(300.0f, 400.0f, 1.0f),
            glm::vec3(0.0f, 200.0f, 0.0f));

        bird.texture = "flap";
        bird.controllable = true;

        GameObject bg = GameObject(
            glm::vec3(800.0f, 600.0f, 0.0f),
            glm::vec3(0.0f, 0.0f, 1.0f),
            glm::vec3(-200.0f, 0.0f, 0.0f));
        bg.texture = "bg";
        bg.repeating = true;

        objects.push_back(std::make_unique<GameObject>(bg));
        objects.push_back(std::make_unique<GameObject>(bird));

        add_pipes(2.0f);
    }
    void play(float deltaTime, PlayerController controller);

private:
    void add_pipes(float pipe_count)
    {
        for (float i = 0.0f; i < pipe_count; i++)
        {
            float offset = i * 600.0f;
            std::cout << std::to_string(offset) << std::endl;

            GameObject pipe = GameObject(
                glm::vec3(125.0f, 250.0f, 0.0f),
                glm::vec3(500.0f + offset, 350.0f, 1.0f),
                glm::vec3(-200.0f, 0.0f, 0.0f));
            pipe.repeating = true;

            GameObject pipe2 = GameObject(
                glm::vec3(125.0f, 250.0f, 0.0f),
                glm::vec3(500.0f + offset, 0.0f, 1.0f),
                glm::vec3(-200.0f, 0.0f, 0.0f));
            pipe2.repeating = true;
            pipe2.rotate = 180.0f;

            pipe.texture = "pipe";
            pipe2.texture = "pipe";

            objects.push_back(std::make_unique<GameObject>(pipe));
            objects.push_back(std::make_unique<GameObject>(pipe2));
        }
    }
};