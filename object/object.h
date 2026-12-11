#pragma once

#include <glm/glm.hpp>
#include <chrono>
#include <string>
#include <vector>

struct SpriteAnimationClip
{
    std::string name = "Animation";
    std::string assetId;
    int frameWidth = 0;
    int frameHeight = 0;
    int columns = 1;
    int startFrame = 0;
    int frameCount = 1;
    int margin = 0;
    int spacing = 0;
    int canvasWidth = 0;
    int canvasHeight = 0;
    float fps = 8.0f;
    bool loop = true;
    std::vector<glm::ivec4> frameRects;
};

class GameObject
{
public:
    std::string objectId;
    std::string parentId;
    std::string scriptName;
    std::string vfxPreset;
    std::string currentAnimation;
    std::vector<SpriteAnimationClip> animationClips;
    bool overrideAppearance = false;
    bool overridePhysics = false;
    bool overrideHealth = false;
    bool overrideAttacks = false;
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
    // Optional per-frame source rectangles (x, y, width, height) for irregular atlases.
    std::vector<glm::ivec4> animationFrameRects;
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
    // Starting/runtime health. A value of zero means this object is not a
    // damageable target until health is assigned in Object Properties.
    float health = 0.0f;
    float flashAmount = 0.0f; // Runtime-only sprite hit flash, from 0 to 1.
    std::string hitVfxPreset;
    std::string deathVfxPreset;
    std::vector<std::string> attackIds;
    bool runtimeHidden = false;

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
