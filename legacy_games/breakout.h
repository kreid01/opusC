#pragma once

#include "resource_manager.h"
#include <ranges>
#include <fstream>
#include <stdexcept>
#include <nlohmann/json.hpp>

struct BrickLayer
{
    int layer;
    int health;
    glm::vec4 colour;
    std::vector<int> skipped;
};

class Colours
{
public:
    static glm::vec4 red() { return {1.0f, 0.0f, 0.0f, 1.0f}; }
    static glm::vec4 orange() { return {1.0f, 0.5f, 0.0f, 1.0f}; }
    static glm::vec4 yellow() { return {1.0f, 1.0f, 0.0f, 1.0f}; }
    static glm::vec4 green() { return {0.0f, 1.0f, 0.0f, 1.0f}; }
    static glm::vec4 blue() { return {0.0f, 0.0f, 1.0f, 1.0f}; }
    static glm::vec4 indigo() { return {0.29f, 0.0f, 0.51f, 1.0f}; }
    static glm::vec4 violet() { return {0.56f, 0.0f, 1.0f, 1.0f}; }
};

class Breakout
{
public:
    std::vector<std::unique_ptr<GameObject>> objects;
    void play(float deltaTime, PlayerController controller);
    void reset();

    Breakout()
    {
        Mesh mesh = ResourceManager::getMesh("square");

        GameObject player = GameObject(
            glm::vec3(0.3f, 0.05f, 1.0f),
            glm::vec3(0.0f, -0.8f, 1.0f),
            glm::vec3(0.0f, 0.0f, 0.0f));

        player.collision = true;
        player.controllable = true;
        player.mesh = mesh;

        GameObject ball = GameObject(
            glm::vec3(0.03f, 0.04f, 1.0f),
            glm::vec3(0.0f, -0.7f, 0.0f),
            glm::vec3(0.5f, 1.f, 0.0f));

        ball.collision = true;
        ball.bounce = true;
        ball.circle = true;
        ball.mesh = mesh;

        ball.can_launch();

        objects.push_back(std::make_unique<GameObject>(player));
        objects.push_back(std::make_unique<GameObject>(ball));

        objects[1]->linked = objects[0].get();

        add_lives(mesh, 3);

        for (const BrickLayer &layer : load_level())
        {
            add_bricks(layer, mesh);
        }
    }

private:
    int lives = 3;
    void life_lost()
    {
        lives -= 1;
    }

    void move_objects(PlayerController controller);

    void export_level(std::vector<BrickLayer> brickLayers)
    {
        nlohmann::json data;
        for (const BrickLayer &brick : brickLayers)
        {
            const nlohmann::json entry = {{"layer", brick.layer},
                                           {"health", brick.health},
                                           {"colour", {brick.colour.r, brick.colour.g, brick.colour.b, brick.colour.a}},
                                           {"skipped", brick.skipped}};
            data["level_1"].push_back(entry);
            data["level_2"].push_back(entry);
        }

        std::ofstream file("breakout.json");
        if (!file.is_open())
            throw std::runtime_error("Could not write breakout.json");
        file << data.dump(4);
    }

    std::vector<BrickLayer> load_level()
    {
        std::ifstream file("breakout.json");
        if (!file.is_open())
            throw std::runtime_error("Could not open breakout.json");

        const nlohmann::json data = nlohmann::json::parse(file);
        const std::string levelKey = "level_1";
        std::vector<BrickLayer> bricks;
        if (!data.contains(levelKey) || !data[levelKey].is_array())
            return bricks;

        for (const auto &entry : data[levelKey])
        {
            BrickLayer brick;
            brick.layer = entry.at("layer").get<int>();
            brick.health = entry.at("health").get<int>();
            const auto &colour = entry.at("colour");
            brick.colour = glm::vec4(colour.at(0).get<float>(), colour.at(1).get<float>(),
                                     colour.at(2).get<float>(), colour.at(3).get<float>());
            brick.skipped = entry.at("skipped").get<std::vector<int>>();
            bricks.push_back(std::move(brick));
        }
        return bricks;
    }

    void add_lives(Mesh mesh, int lives)
    {
        for (float i = 0.0f; i < lives; i++)
        {
            float offset = i / 20.f;

            GameObject life = GameObject(
                glm::vec3(0.03f, 0.04f, 1.0f),
                glm::vec3(-0.95f + offset, 0.95f, 0.0f),
                glm::vec3(0.0f, 0.0f, 0.0f));

            life.circle = true;
            life.mesh = mesh;

            life.perishable = true;
            life.perished = false;

            objects.push_back(std::make_unique<GameObject>(life));
        }
    }

    void add_bricks(BrickLayer brickLayer, Mesh mesh)
    {
        for (float i = 0.0f; i < 19; i++)
        {
            if (std::ranges::find(brickLayer.skipped, i) != brickLayer.skipped.end())
            {
                continue;
            }

            float offset = i / 9.5f;
            float layer_offset = 0.06f * brickLayer.layer;

            GameObject brick = GameObject(
                glm::vec3(0.1f, 0.05f, 1.0f),
                glm::vec3(-0.95 + offset, 0.85f - layer_offset, 1.0f),
                glm::vec3(0.0f, 0.0f, 0.0f));

            brick.collision = true;
            brick.mesh = mesh;

            brick.health = brickLayer.health;
            brick.colour = brickLayer.colour;

            objects.push_back(std::make_unique<GameObject>(brick));
        }
    }
};
