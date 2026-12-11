#pragma once

#include <meshes.h>
#include "shader.h"

class GameObject
{
public:
    glm::vec3 _og_position;
    glm::vec3 _position;
    glm::vec3 _scale;
    glm::vec3 _velocity;
    glm::vec3 _og_velocity;

    bool circle = false;
    bool collision = false;
    bool bounce = false;
    std::optional<Mesh> mesh;
    std::string texture;
    std::string name;
    std::string assetId;
    glm::vec3 rotation3D{0.0f};

    bool pacing = false;
    float pacing_perimeter;

    bool flipped = false;

    glm::vec4 colour = glm::vec4(1.0f);
    glm::vec4 hitbox{0.0f, 0.0f, 0.0f, 0.5f};
    bool showhitbox = false;
    std::optional<int> health;

    bool controllable = false;
    bool launchable = false;
    bool launched = false;
    float rotate = 0.0f;
    GameObject *linked = nullptr;
    bool passed = false;

    bool jumped = false;
    bool falling = true;
    float ground_plane;

    bool repeating = false;
    bool procedural = false;

    bool gravity = false;

    glm::vec3 offset;
    float repeat_threshold;

    bool mirrored = false;

    bool perishable = false;
    bool perished = false;

    glm::vec4 get_sprite_dimensions()
    {
        return glm::vec4(
            _position.x,
            _position.x + _scale.x,
            _position.y,
            _position.y + _scale.y);
    }

    glm::vec4 get_dimensions()
    {
        glm::vec3 half_scale = _scale * 0.5f;

        return glm::vec4(
            _position.x - half_scale.x,
            _position.x + half_scale.x,
            _position.y - half_scale.y,
            _position.y + half_scale.y);
    }

    int hit_count = 0;

    void increment_hit_count()
    {
        hit_count += 1;

        if (hit_count == 4 || hit_count == 12)
        {
            _velocity *= 1.15;
        }
    }

    void can_launch()
    {
        launchable = true;
        launched = false;
        _velocity = glm::vec3(0.0f, 0.0f, 0.0f);
    }

    GameObject(glm::vec3 scale, glm::vec3 position,
               glm::vec3 velocity)
        : _scale(scale),
          _position(position),
          _og_position(position),
          _velocity(velocity),
          _og_velocity(velocity)
    {
    }
};

static bool approximate(float val1, float val2, float tolerance)
{
    return std::abs(val2 - val1) <= tolerance;
}

static bool pass_through(GameObject &bird, GameObject &pipe)
{
    if (pipe.passed)
        return false;

    float birdRight = bird.get_sprite_dimensions().y;
    float pipeRight = pipe.get_sprite_dimensions().y;

    if (birdRight >= pipeRight)
    {
        pipe.passed = true;
        return true;
    }

    return false;
}

static bool collision(GameObject &obj1, GameObject &obj2)
{
    glm::vec4 dim_1 = obj1.get_sprite_dimensions();
    glm::vec4 dim_2 = obj2.get_sprite_dimensions();

    float tolerance = 0.0f;

    bool collision =
        dim_1.y - tolerance >= dim_2.x &&
        dim_1.x + tolerance <= dim_2.y &&
        dim_1.w - tolerance >= dim_2.z &&
        dim_1.z + tolerance <= dim_2.w;

    return collision;
}

static void check_ground_collision(GameObject &object, GameObject &object2)
{
    if (collision(object, object2))
    {
        glm::vec4 dim_1 = object.get_sprite_dimensions();
        glm::vec4 dim_2 = object2.get_sprite_dimensions();

        float overlapX = std::min(dim_1.y, dim_2.y) -
                         std::max(dim_1.x, dim_2.x);

        float overlapY = std::min(dim_1.w, dim_2.w) -
                         std::max(dim_1.z, dim_2.z);

        if (overlapX < overlapY)
        {
            if (object._position.x > object2._position.x)
            {
                object._position.x = object._position.x + overlapX;
            }
            else
            {
                object._position.x = object._position.x - overlapX;
            }
        }
        else
        {
            object._position.y = object._position.y - overlapY;
            object.ground_plane = object._position.y;
        }
    }
}

static bool check_collision(GameObject &ball, GameObject &brick)
{
    glm::vec4 ballDimensions = ball.get_dimensions();
    glm::vec4 brickDimensions = brick.get_dimensions();

    if (brick.health == 0 || ball.bounce == false)
        return false;

    // Check AABB intersection
    if (ballDimensions.y < brickDimensions.x ||
        ballDimensions.x > brickDimensions.y ||
        ballDimensions.w < brickDimensions.z ||
        ballDimensions.z > brickDimensions.w)
    {
        return false;
    }

    // Calculate penetration
    float overlapX = std::min(ballDimensions.y, brickDimensions.y) -
                     std::max(ballDimensions.x, brickDimensions.x);

    float overlapY = std::min(ballDimensions.w, brickDimensions.w) -
                     std::max(ballDimensions.z, brickDimensions.z);

    if (brick.health.has_value())
    {
        brick.health.value() -= 1;
        ball.increment_hit_count();
    }

    if (brick.controllable && ball.bounce)
    {
        float offset = ball._position.x - brick._position.x;
        float halfWidth = (brickDimensions.y - brickDimensions.x) / 2.0f;
        float normal = offset / halfWidth;

        normal = std::clamp(normal, -1.0f, 1.0f);

        float maxAngle = glm::radians(60.f);
        float angle = normal * maxAngle;

        float speed = glm::length(ball._velocity);

        ball._velocity.x = speed * std::sin(angle);
        ball._velocity.y = speed * std::cos(angle);

        return true;
    }

    if (ball.bounce)
    {
        if (overlapX < overlapY)
        {
            ball._velocity.x *= -1.0f;

            // Push ball out horizontally
            float direction = ball._position.x < brick._position.x ? -1.0f : 1.0f;
            ball._position.x += direction * overlapX;
        }
        else
        {
            ball._velocity.y *= -1.0f;

            // Push ball out vertically
            float direction = ball._position.y < brick._position.y ? -1.0f : 1.0f;
            ball._position.y += direction * overlapY;
        }
    }

    return true;
}

static void check_wall_collision(std::unique_ptr<GameObject> &obj, float deltaTime, std::function<void()> reset)
{
    glm::vec4 dimensions = obj->get_dimensions();

    if (dimensions.x + (obj->_velocity.x * deltaTime) <= -1.0f ||
        dimensions.y + (obj->_velocity.x * deltaTime) >= 1.0f)
    {
        if (obj->bounce)
        {
            obj->_velocity.x *= -1.0f;
            // reset(obj->_velocity.x > 0.0f);
            return;
        }
        else
        {
            obj->_velocity.x = 0.0f;
        }
    }

    if (dimensions.z + (obj->_velocity.y * deltaTime) <= -1.0f ||
        dimensions.w + (obj->_velocity.y * deltaTime) >= 1.0f)
    {
        if (obj->bounce)
        {
            reset();
            obj->_velocity.y *= -1.0f;
        }
        else
        {
            obj->_velocity.y = 0.0f;
        }
    }
}

static void reset_objects(std::vector<std::unique_ptr<GameObject>> *objects)
{
    for (auto &object : *objects)
    {
        object->_position = object->_og_position + object->offset;
        object->_velocity = object->_og_velocity;
        object->perished = false;
    }
}

static void draw_objects(std::vector<std::unique_ptr<GameObject>> *objects, float deltaTime, Shader shader_program, std::function<void()> reset)
{
    for (auto &object : *objects)
    {
        if (object->health.has_value() && object->health.value() == 0)
        {
            continue;
        }

        if (object->perishable == true && object->perished == true)
        {
            continue;
        }

        for (auto &object2 : *objects)
        {
            if (object2->collision && object != object2)
            {
                check_collision(*object, *object2);
            }
        }

        shader_program.use();
        check_wall_collision(object, deltaTime, reset);

        object->_position += object->_velocity * deltaTime;

        int scale_location = glGetUniformLocation(shader_program.get_id(), "scale");
        glUniform3f(scale_location, object->_scale.r,
                    object->_scale.g, object->_scale.b);

        int position = glGetUniformLocation(shader_program.get_id(), "position");
        glUniform3f(position, object->_position.r,
                    object->_position.g, object->_position.b);

        int colour = glGetUniformLocation(shader_program.get_id(), "colour");

        glm::vec4 objColour = object->colour;
        glUniform4f(colour, objColour.r, objColour.g, objColour.b, objColour.a);

        int circle_location = glGetUniformLocation(shader_program.get_id(), "circle");
        glUniform1i(circle_location, object->circle);

        if (object->mesh.has_value())
        {
            object->mesh.value().draw();
        }
    }
}

class PlayerController
{
public:
    bool p1_forward;
    bool p1_backward;

    bool p2_forward;
    bool p2_backward;

    bool launched;

    void p1_move(bool forward)
    {
        p1_forward = forward, p1_backward = !forward;
    }
    void p2_move(bool forward)
    {
        p2_forward = forward, p2_backward = !forward;
    }
    void clear_move()
    {
        p1_forward = false, p2_forward = false, p1_backward = false, p2_backward = false;
        launched = false;
    }
    void fall()
    {
        launched = false;
    }
    void fire()
    {
        launched = true;
    }
};
