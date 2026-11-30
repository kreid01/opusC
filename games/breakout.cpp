#include <iostream>
#include <optional>
#include <vector>
#include <string>
#include <fstream>
#include <memory>
#include <utility>

#define GLFW_INCLUDE_NONE
#include <glad/glad.h>

#include <glm/glm.hpp>
#include <meshes.h>

#include <imgui.h>
#include <imgui_impl_opengl3.h>

#include "miniaudio.h"
#include "object.h"
#include "breakout.h"

extern int shader_program;
extern ma_engine engine;

void move_object_horizontally(GameObject *object, PlayerController controller)
{
    if (controller.p1_forward)
        object->_velocity.x = 1.0f;
    else if (controller.p1_backward)
        object->_velocity.x = -1.0f;
    else
        object->_velocity.x = 0;
}

void Breakout::move_objects(PlayerController controller)
{
    if (controller.launched)
    {
        for (auto &object : objects)
        {
            if (object->launchable == true)
            {
                object->launched = true;
                object->_velocity = object->_og_velocity;
            }
        }
    }

    for (auto &object : objects)
    {
        if (object->controllable == true)
        {
            move_object_horizontally(object.get(), controller);
        }
        else if (object->linked->controllable == true && object->launched == false)
        {
            move_object_horizontally(object.get(), controller);
        }
    }
}

void Breakout::reset()
{
    life_lost();
    bool life_removed = false;

    for (auto &object : objects)
    {
        if (object->perishable == true && object->perished == false && life_removed == false)
        {
            object->perished = true;
            life_removed = true;
        }

        object->_velocity = object->_og_velocity;
        object->_position = object->_og_position;

        if (object->launchable)
        {
            object->can_launch();
        }
    }
}

void Breakout::play(float deltaTime, PlayerController controller)
{
    move_objects(controller);
    draw_objects(&objects, deltaTime, shader_program, [this]()
                 { reset(); });
}