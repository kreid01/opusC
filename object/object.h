#pragma once

#include <glm/glm.hpp>
#include <chrono>
#include <string>

class GameObject
{
public:
    std::string objectId;
    std::string parentId;
    std::string scriptName;
    bool overrideAppearance = false;
    bool overridePhysics = false;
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
    glm::vec4 spriteUV{0.0f, 0.0f, 1.0f, 1.0f};
    bool useSpriteUV = false;
    bool spriteAnimated = false;
    int animationFrameWidth = 0;
    int animationFrameHeight = 0;
    int animationFrameCount = 1;
    int animationStartFrame = 0;
    int animationColumns = 1;
    int animationMargin = 0;
    int animationSpacing = 0;
    float animationFPS = 8.0f;
    bool animationLoop = true;
    float animationElapsed = 0.0f;
    bool showhitbox = false;
    bool gravity = false;
    bool rigidBody = false;

    GameObject(glm::vec3 scale, glm::vec3 position)
        : objectId(make_object_id()), _position(position), _scale(scale)
    {
    }

private:
    static std::string make_object_id()
    {
        static const auto sessionId = std::chrono::steady_clock::now().time_since_epoch().count();
        static unsigned long long nextId = 0;
        return std::to_string(sessionId) + "-" + std::to_string(++nextId);
    }
};
