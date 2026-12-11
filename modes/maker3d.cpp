#include "maker3d.h"
#include "prefab.h"
#include "resource_manager.h"
#include <glm/gtc/matrix_transform.hpp>
#include <glm/glm.hpp>
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <algorithm>
#include <cmath>
#include <limits>

extern GLFWwindow *window;

float mouseWheel = 0.0f;

void scroll_callback(GLFWwindow *window, double xoffset, double yoffset)
{
    mouseWheel += static_cast<float>(yoffset);
}

glm::vec3 Maker3D::world_position_from_viewport_point(glm::vec2 normalizedPoint, float aspect) const
{
    const glm::vec3 direction(
        cos(verticalAngle) * sin(horizontalAngle),
        sin(verticalAngle),
        cos(verticalAngle) * cos(horizontalAngle));
    const glm::vec3 right(
        sin(horizontalAngle - 3.14f / 2.0f),
        0.0f,
        cos(horizontalAngle - 3.14f / 2.0f));
    const glm::vec3 up = glm::cross(right, direction);

    const float fov = glm::clamp(initialFoV - 5.0f * mouseWheel, 1.0f, 90.0f);
    const glm::mat4 projection = glm::perspective(glm::radians(fov), aspect, 0.1f, 100.0f);
    const glm::mat4 view = glm::lookAt(position, position + direction, up);

    const glm::vec2 ndc(normalizedPoint.x * 2.0f - 1.0f, 1.0f - normalizedPoint.y * 2.0f);
    glm::vec4 rayCamera = glm::inverse(projection) * glm::vec4(ndc, -1.0f, 1.0f);
    rayCamera = glm::vec4(rayCamera.x, rayCamera.y, -1.0f, 0.0f);
    const glm::vec3 rayDirection = glm::normalize(glm::vec3(glm::inverse(view) * rayCamera));

    constexpr float gridHeight = -1.0f;
    if (std::abs(rayDirection.y) < 0.0001f)
        return position + direction * 5.0f;

    const float distance = (gridHeight - position.y) / rayDirection.y;
    if (distance <= 0.0f || distance > 500.0f)
        return position + direction * 5.0f;

    // The model origins sit one unit above the grid plane.
    return position + rayDirection * distance + glm::vec3(0.0f, 1.0f, 0.0f);
}

void Maker3D::add_model_instance(const std::string &assetId, glm::vec3 instancePosition)
{
    auto object = std::make_unique<GameObject>(glm::vec3(1.0f), instancePosition);
    object->assetId = assetId;
    object->name = assetId;
    add_game_object(std::move(object));
}

void Maker3D::add_vfx_instance(const VFX::Preset &preset, glm::vec3 instancePosition)
{
    const float side = std::max(0.1f, preset.size);
    auto object = std::make_unique<GameObject>(glm::vec3(side), instancePosition);
    object->name = preset.name;
    object->vfxPreset = preset.name;
    add_game_object(std::move(object));
}

void Maker3D::select_model_from_viewport_point(glm::vec2 normalizedPoint, float aspect)
{
    if (objects().empty() || aspect <= 0.0f)
        return;

    const glm::vec3 direction(
        cos(verticalAngle) * sin(horizontalAngle),
        sin(verticalAngle),
        cos(verticalAngle) * cos(horizontalAngle));
    const glm::vec3 right(
        sin(horizontalAngle - 3.14f / 2.0f), 0.0f,
        cos(horizontalAngle - 3.14f / 2.0f));
    const glm::vec3 up = glm::cross(right, direction);
    const float fov = glm::clamp(initialFoV - 5.0f * mouseWheel, 1.0f, 90.0f);
    const glm::mat4 projection = glm::perspective(glm::radians(fov), aspect, 0.1f, 100.0f);
    const glm::mat4 view = glm::lookAt(position, position + direction, up);
    const glm::vec2 ndc(normalizedPoint.x * 2.0f - 1.0f, 1.0f - normalizedPoint.y * 2.0f);
    glm::vec4 rayCamera = glm::inverse(projection) * glm::vec4(ndc, -1.0f, 1.0f);
    rayCamera = glm::vec4(rayCamera.x, rayCamera.y, -1.0f, 0.0f);
    const glm::vec3 ray = glm::normalize(glm::vec3(glm::inverse(view) * rayCamera));

    int nearest = -1;
    float nearestDistance = std::numeric_limits<float>::max();
    for (int i = 0; i < static_cast<int>(objects().size()); ++i)
    {
        const auto &object = objects()[i];
        const glm::vec3 offset = position - object->_position;
        const float largestScale = std::max({std::abs(object->_scale.x), std::abs(object->_scale.y),
                                             std::abs(object->_scale.z)});
        const float radius = std::max(0.5f, largestScale * 0.75f);
        const float b = glm::dot(offset, ray);
        const float c = glm::dot(offset, offset) - radius * radius;
        const float discriminant = b * b - c;
        if (discriminant < 0.0f)
            continue;
        const float distance = -b - std::sqrt(discriminant);
        if (distance >= 0.0f && distance < nearestDistance)
        {
            nearest = i;
            nearestDistance = distance;
        }
    }
    selected_object() = nearest;
}

void Maker3D::manipulate_selected_model(float x, float y, float width, float height)
{
    if (width <= 0.0f || height <= 0.0f)
        return;

    const glm::vec3 direction(
        cos(verticalAngle) * sin(horizontalAngle),
        sin(verticalAngle),
        cos(verticalAngle) * cos(horizontalAngle));
    const glm::vec3 right(
        sin(horizontalAngle - 3.14f / 2.0f),
        0.0f,
        cos(horizontalAngle - 3.14f / 2.0f));
    const glm::vec3 up = glm::cross(right, direction);
    const glm::mat4 view = glm::lookAt(position, position + direction, up);
    const float fov = glm::clamp(initialFoV - 5.0f * mouseWheel, 1.0f, 90.0f);
    const glm::mat4 projection = glm::perspective(glm::radians(fov), width / height, 0.1f, 100.0f);
    manipulate_selected_object(x, y, width, height, view, projection, false);
}

void Maker3D::draw_hitbox_overlays(float x, float y, float width, float height)
{
    if (width <= 0.0f || height <= 0.0f)
        return;

    const glm::vec3 direction(
        cos(verticalAngle) * sin(horizontalAngle),
        sin(verticalAngle),
        cos(verticalAngle) * cos(horizontalAngle));
    const glm::vec3 right(
        sin(horizontalAngle - 3.14f / 2.0f),
        0.0f,
        cos(horizontalAngle - 3.14f / 2.0f));
    const glm::vec3 up = glm::cross(right, direction);
    const glm::mat4 view = glm::lookAt(position, position + direction, up);
    const float fov = glm::clamp(initialFoV - 5.0f * mouseWheel, 1.0f, 90.0f);
    const glm::mat4 projection = glm::perspective(glm::radians(fov), width / height, 0.1f, 100.0f);
    MakerScene::draw_hitbox_overlays(x, y, width, height, view, projection, false);
}

void Maker3D::show(float deltaTime, bool allowMouseLook, float effectDeltaTime,
                   bool allowCameraNavigation)
{
    if (effectDeltaTime < 0.0f)
        effectDeltaTime = deltaTime;
    glDisable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);

    glfwSetScrollCallback(window, scroll_callback);

    const bool looking = allowMouseLook &&
                         glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS;
    if (looking)
    {
        glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_HIDDEN);
        double xpos, ypos;
        glfwGetCursorPos(window, &xpos, &ypos);
        int windowWidth, windowHeight;
        glfwGetWindowSize(window, &windowWidth, &windowHeight);
        const double centerX = windowWidth * 0.5;
        const double centerY = windowHeight * 0.5;

        if (mouseInitialized)
        {
            horizontalAngle += mouseSpeed * deltaTime * static_cast<float>(centerX - xpos);
            verticalAngle += mouseSpeed * deltaTime * static_cast<float>(centerY - ypos);
        }
        else
        {
            mouseInitialized = true;
        }
        glfwSetCursorPos(window, centerX, centerY);
    }
    else if (mouseInitialized)
    {
        glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
        mouseInitialized = false;
    }

    glm::vec3 direction(
        cos(verticalAngle) * sin(horizontalAngle),
        sin(verticalAngle),
        cos(verticalAngle) * cos(horizontalAngle));

    glm::vec3 right = glm::vec3(
        sin(horizontalAngle - 3.14f / 2.0f),
        0,
        cos(horizontalAngle - 3.14f / 2.0f));

    if (allowCameraNavigation)
    {
        if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS)
            position += direction * deltaTime * speed;
        if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS)
            position -= direction * deltaTime * speed;
        if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS)
            position -= right * deltaTime * speed;
        if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS)
            position += right * deltaTime * speed;
    }

    glm::vec3 up = glm::cross(right, direction);
    float FoV = glm::clamp(initialFoV - 5.0f * mouseWheel, 1.0f, 90.0f);

    GLint viewport[4];
    glGetIntegerv(GL_VIEWPORT, viewport);

    const glm::mat4 model(1.0f);
    const float aspect = viewport[3] > 0
                             ? static_cast<float>(viewport[2]) / static_cast<float>(viewport[3])
                             : 1.0f;
    const glm::mat4 projection = glm::perspective(glm::radians(FoV), aspect, 0.1f, 100.0f);
    const glm::mat4 view = glm::lookAt(position, position + direction, up);
    const glm::mat4 viewProjection = projection * view;

    static Mesh gridMesh{std::vector<float>{
        -200.0f, -1.0f, -200.0f,
        -200.0f, -1.0f,  200.0f,
         200.0f, -1.0f,  200.0f,
        -200.0f, -1.0f, -200.0f,
         200.0f, -1.0f,  200.0f,
         200.0f, -1.0f, -200.0f}};

    Shader gridShader = ResourceManager::getShader("grid");
    gridShader.use();
    gridShader.setMatrix4("MVP", viewProjection);
    gridShader.setVector3f("CameraPosition", position);
    gridMesh.draw();

    if (vfxLibrary != nullptr && !vfxRenderer)
        vfxRenderer = std::make_unique<VFX::Renderer>(ResourceManager::getShader("vfx"));

    Shader shader = ResourceManager::getShader("cube");
    shader.use();
    glm::vec3 lightPosition(4.0f, 4.0f, 4.0f);
    shader.setVector3f("LightPositionWorldSpace", lightPosition);

    shader.setMatrix4("View", view);

    for (const auto &object : objects())
    {
        if (object->runtimeHidden)
            continue;
        if (!object->vfxPreset.empty() && effectDeltaTime > 0.0f)
            object->animationElapsed += effectDeltaTime;
        if (vfxLibrary != nullptr && vfxRenderer && !object->vfxPreset.empty())
        {
            if (const VFX::Preset *preset = vfxLibrary->find(object->vfxPreset))
                vfxRenderer->draw_billboard(viewProjection, *object, *preset,
                                            object->animationElapsed, right, up);
        }

        const GameObject properties = Prefabs::resolved_properties(scene(), *object);
        const auto meshIt = ResourceManager::Meshes.find(properties.assetId);
        if (meshIt == ResourceManager::Meshes.end())
            continue;

        glm::mat4 instanceModel(1.0f);
        instanceModel = glm::translate(instanceModel, object->_position);
        instanceModel = glm::rotate(instanceModel, object->rotation3D.x, glm::vec3(1.0f, 0.0f, 0.0f));
        instanceModel = glm::rotate(instanceModel, object->rotation3D.y, glm::vec3(0.0f, 1.0f, 0.0f));
        instanceModel = glm::rotate(instanceModel, object->rotation3D.z, glm::vec3(0.0f, 0.0f, 1.0f));
        instanceModel = glm::scale(instanceModel, object->_scale);

        shader.setMatrix4("MVP", viewProjection * instanceModel);
        shader.setMatrix4("Model", instanceModel);
        meshIt->second.draw();
    }
    if (!runtimeProjectiles.empty())
    {
        static Mesh projectileCube(
            std::vector<float>{
                -0.5f,-0.5f,-0.5f,  0.5f,-0.5f,-0.5f,  0.5f, 0.5f,-0.5f, -0.5f, 0.5f,-0.5f,
                -0.5f,-0.5f, 0.5f,  0.5f,-0.5f, 0.5f,  0.5f, 0.5f, 0.5f, -0.5f, 0.5f, 0.5f},
            std::vector<unsigned int>{
                0,2,1, 0,3,2, 4,5,6, 4,6,7, 0,1,5, 0,5,4,
                3,7,6, 3,6,2, 0,4,7, 0,7,3, 1,2,6, 1,6,5});
        Shader projectileShader = ResourceManager::getShader("projectile");
        projectileShader.use();
        glDisable(GL_CULL_FACE);
        for (const RuntimeProjectileVisual &visual : runtimeProjectiles)
        {
            const glm::mat4 model = glm::translate(glm::mat4(1.0f), visual.position) *
                                    glm::scale(glm::mat4(1.0f), visual.size);
            projectileShader.setMatrix4("MVP", viewProjection * model);
            projectileShader.setVector4f("Tint", visual.tint);
            projectileCube.draw();
        }
        glEnable(GL_CULL_FACE);
    }
    for (auto effect = transientVfx.begin(); effect != transientVfx.end();)
    {
        if (effectDeltaTime > 0.0f)
            effect->elapsed += effectDeltaTime;
        if (effect->elapsed >= 0.9f)
        {
            effect = transientVfx.erase(effect);
            continue;
        }
        if (vfxLibrary != nullptr && vfxRenderer)
        {
            if (const VFX::Preset *preset = vfxLibrary->find(effect->preset))
            {
                const float multiplier = std::max(0.1f, preset->size) * 1.5f;
                GameObject instance(glm::vec3(std::max(0.5f, effect->scale.x * multiplier),
                                              std::max(0.5f, effect->scale.y * multiplier),
                                              std::max(0.5f, effect->scale.z * multiplier)),
                                    effect->position);
                vfxRenderer->draw_billboard(viewProjection, instance, *preset,
                                            effect->elapsed, right, up);
            }
        }
        ++effect;
    }
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
}
