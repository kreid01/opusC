#pragma once

#include <glm/glm.hpp>
#include <string>

class GameObject
{
public:
    glm::vec3 _position{0.0f};
    glm::vec3 _scale{1.0f};
    glm::vec3 velocity{0.0f};
    std::string texture;
    std::string name;
    std::string assetId;
    glm::vec3 rotation3D{0.0f};
    float rotate = 0.0f;
    bool flipped = false;
    glm::vec4 colour{1.0f};
    glm::vec4 hitbox{0.0f, 0.0f, 0.0f, 0.5f};
    bool showhitbox = false;
    bool gravity = false;
    bool rigidBody = false;

    GameObject(glm::vec3 scale, glm::vec3 position)
        : _position(position), _scale(scale)
    {
    }
};
