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
        ResourceManager::loadTexture("../textures/art/plat_j.png", true, "jump");
        ResourceManager::loadTexture("../textures/art/plat_1.png", true, "plat_1");
        ResourceManager::loadTexture("../textures/art/plat_2.png", true, "plat_2");
        ResourceManager::loadTexture("../textures/art/plat_3.png", true, "plat_3");

        GameObject player = GameObject(
            glm::vec3(100.0f, 100.0f, 0.0f),
            glm::vec3(100.0f, 400.0f, 1.0f),
            glm::vec3(0.0f, 0.0f, 0.0f));

        player.texture = "player";
        player.gravity = true;
        player.controllable = true;
        player.collision = true;
        player.name = "Player";
        player.ground_plane = 400.0f;

        GameObject enemy = GameObject(
            glm::vec3(200.0f, 200.0f, 0.0f),
            glm::vec3(500.0f, 300.0f, 1.0f),
            glm::vec3(50.0f, 0.0f, 0.0f));

        enemy.texture = "enemy";
        enemy.name = "Enemy";
        enemy.flipped = true;

        enemy.pacing = true;
        enemy.pacing_perimeter = 100.0f;

        GameObject plat = GameObject(
            glm::vec3(300.0f, 150.0f, 0.0f),
            glm::vec3(0.0f, 450.0f, 1.0f),
            glm::vec3(0.0f, 0.0f, 0.0f));
        plat.texture = "plat_1";
        plat.name = "Plat 1";

        GameObject plat_2 = GameObject(
            glm::vec3(300.0f, 150.0f, 0.0f),
            glm::vec3(300.0f, 450.0f, 1.0f),
            glm::vec3(0.0f, 0.0f, 0.0f));
        plat_2.texture = "plat_3";
        plat_2.name = "Plat 2";

        GameObject plat_3 = GameObject(
            glm::vec3(300.0f, 150.0f, 0.0f),
            glm::vec3(600.0f, 450.0f, 1.0f),
            glm::vec3(0.0f, 0.0f, 0.0f));
        plat_3.texture = "plat_2";
        plat_3.name = "Plat 3";

        GameObject jump = GameObject(
            glm::vec3(50.0f, 80.0f, 0.0f),
            glm::vec3(300.0f, 400.0f, 1.0f),
            glm::vec3(0.0f, 0.0f, 0.0f));
        jump.texture = "jump";
        jump.name = "Jump Plat";
        jump.collision = true;

        // objects.push_back(std::make_unique<GameObject>(bg));
        objects.push_back(std::make_unique<GameObject>(plat));
        objects.push_back(std::make_unique<GameObject>(plat_2));
        objects.push_back(std::make_unique<GameObject>(plat_3));
        objects.push_back(std::make_unique<GameObject>(player));
        objects.push_back(std::make_unique<GameObject>(enemy));
        objects.push_back(std::make_unique<GameObject>(jump));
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