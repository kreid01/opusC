#include "shader.h"
#include <glm/gtc/matrix_transform.hpp>
#include "resource_manager.h"
#include "sprite_renderer.h"
#include "object.h"
#include <random>

extern SpriteRenderer *renderer;

class FlappyBird
{
public:
    std::vector<std::unique_ptr<GameObject>> objects;
    std::optional<float> time_of_jump;
    int score = 0;
    bool game_over = false;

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
        bird.collision = true;

        GameObject bg = GameObject(
            glm::vec3(800.0f, 600.0f, 0.0f),
            glm::vec3(0.0f, 0.0f, 1.0f),
            glm::vec3(-200.0f, 0.0f, 0.0f));
        bg.texture = "bg";
        bg.repeating = true;
        bg.repeat_threshold = 800.0f;

        objects.push_back(std::make_unique<GameObject>(bg));
        objects.push_back(std::make_unique<GameObject>(bird));

        add_pipes(0.0f);
        add_pipes(400.0f);
        add_pipes(800.0f);
    }
    void play(float deltaTime, PlayerController controller);

private:
    void reset();
    void add_pipes(float offset)
    {
        GameObject pipe = GameObject(
            glm::vec3(125.0f, 250.0f, 0.0f),
            glm::vec3(800.0f, 400.0f, 1.0f),
            glm::vec3(-200.0f, 0.0f, 0.0f));

        pipe.mirrored = true;
        pipe.texture = "pipe";
        pipe.procedural = true;
        pipe.repeat_threshold = 1200.0f;
        pipe._position.x += offset;
        pipe.offset = glm::vec3(offset, 0.0f, 0.0f);
        pipe.collision = true;
        objects.push_back(std::make_unique<GameObject>(pipe));
    }

    int random_number(int min, int max)
    {
        static std::random_device rd;
        static std::mt19937 gen(rd());

        std::uniform_int_distribution<int> dist(min, max);

        return dist(gen);
    }
};