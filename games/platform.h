#include "shader.h"
#include <glm/gtc/matrix_transform.hpp>
#include "resource_manager.h"
#include "sprite_renderer.h"
#include "object.h"
#include <random>

extern SpriteRenderer *renderer;

class Platformer
{
public:
    std::vector<std::unique_ptr<GameObject>> objects;
    std::optional<float> time_of_jump;

    Platformer()
    {
        Shader sprite_shader = shader_loader::create_shader_program("../shaders/sprite.vs", "../shaders/sprite.frag", "sprite");

        glm::mat4 projection = glm::ortho(
            0.0f, 800.0f,
            600.0f, 0.0f,
            -1.0f, 1.0f);
        sprite_shader.setInteger("image", 0);
        sprite_shader.setMatrix4("projection", projection);
        renderer = new SpriteRenderer(sprite_shader);

        ResourceManager::loadTexture("../textures/player.png", true, "player");
        ResourceManager::loadTexture("../textures/bg.jpeg", true, "bg");
        ResourceManager::loadTexture("../textures/enemy.png", true, "enemy");

        GameObject player = GameObject(
            glm::vec3(100.0f, 100.0f, 0.0f),
            glm::vec3(100.0f, 500.0f, 1.0f),
            glm::vec3(0.0f, 0.0f, 0.0f));

        player.texture = "player";
        player.gravity = true;
        player.controllable = true;
        player.collision = true;
        player.name = "Player";

        GameObject enemy = GameObject(
            glm::vec3(200.0f, 200.0f, 0.0f),
            glm::vec3(300.0f, 400.0f, 1.0f),
            glm::vec3(0.0f, 0.0f, 0.0f));

        enemy.texture = "enemy";
        enemy.name = "Enemy";
        enemy.collision = true;

        GameObject bg = GameObject(
            glm::vec3(800.0f, 600.0f, 0.0f),
            glm::vec3(0.0f, 0.0f, 1.0f),
            glm::vec3(0.0f, 0.0f, 0.0f));
        bg.texture = "bg";
        bg.name = "Bg";
        bg.repeating = true;
        bg.repeat_threshold = 800.0f;

        objects.push_back(std::make_unique<GameObject>(bg));
        objects.push_back(std::make_unique<GameObject>(player));
        objects.push_back(std::make_unique<GameObject>(enemy));
    }
    void play(float deltaTime, PlayerController controller);

private:
    void reset();

    int random_number(int min, int max)
    {
        static std::random_device rd;
        static std::mt19937 gen(rd());

        std::uniform_int_distribution<int> dist(min, max);

        return dist(gen);
    }
};