#include <meshes.h>
#include "miniaudio.h"

class GameObject
{
public:
    glm::vec3 _og_position;
    glm::vec3 _position;
    glm::vec3 _scale;
    glm::vec3 _velocity;
    glm::vec3 _og_velocity;
    bool _circle;
    bool _collision;
    bool _bounce;
    Mesh _mesh;

    std::optional<glm::vec4> colour;
    std::optional<int> health;

    bool controllable = false;
    bool launchable = false;
    bool launched = false;

    GameObject *linked;

    bool perishable = false;
    bool perished = false;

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
               glm::vec3 velocity, bool circle, bool collision,
               bool bounce, Mesh mesh)
        : _scale(scale),
          _position(position),
          _og_position(position),
          _velocity(velocity),
          _og_velocity(velocity),
          _circle(circle),
          _collision(collision),
          _bounce(bounce),
          _mesh(std::move(mesh))
    {
    }
};

// void play_boom()
// {
//     ma_engine_play_sound(&engine, "assets/boom.mp3", NULL);
// }

static bool check_collision(GameObject &ball, GameObject &brick)
{
    glm::vec4 ballDimensions = ball.get_dimensions();
    glm::vec4 brickDimensions = brick.get_dimensions();

    if (ball._bounce == false || brick.health == 0)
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

    if (brick.controllable)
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

    return true;
}

static void check_wall_collision(std::unique_ptr<GameObject> &obj, float deltaTime, std::function<void()> reset)
{
    glm::vec4 dimensions = obj->get_dimensions();

    if (dimensions.x + (obj->_velocity.x * deltaTime) <= -1.0f ||
        dimensions.y + (obj->_velocity.x * deltaTime) >= 1.0f)
    {
        if (obj->_bounce)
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
        if (obj->_bounce)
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

static void draw_objects(std::vector<std::unique_ptr<GameObject>> *objects, float deltaTime, int shader_program, std::function<void()> reset)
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
            if (object2->_collision && object != object2)
            {
                check_collision(*object, *object2);
            }
        }

        check_wall_collision(object, deltaTime, reset);

        object->_position += object->_velocity * deltaTime;

        int scale_location = glGetUniformLocation(shader_program, "scale");
        glUniform3f(scale_location, object->_scale.r,
                    object->_scale.g, object->_scale.b);

        int position = glGetUniformLocation(shader_program, "position");
        glUniform3f(position, object->_position.r,
                    object->_position.g, object->_position.b);

        int colour = glGetUniformLocation(shader_program, "colour");
        if (object.get()->colour.has_value())
        {
            glm::vec4 objColour = object->colour.value();
            glUniform4f(colour, objColour.r, objColour.g, objColour.b, objColour.a);
        }
        else
        {
            glUniform4f(colour, 1.0f, 1.0f, 1.0f, 1.0f);
        }

        int circle_location = glGetUniformLocation(shader_program, "circle");
        glUniform1i(circle_location, object->_circle);

        object->_mesh.draw();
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
    void fire()
    {
        launched = true;
    }
};
