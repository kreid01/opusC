#include "sandbox.h"
#include "resource_manager.h"
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/glm.hpp>
#include <imgui.h>
#include <ImGuizmo.h>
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

glm::vec3 Sandbox::world_position_from_viewport_point(glm::vec2 normalizedPoint, float aspect) const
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

void Sandbox::add_model_instance(const std::string &assetId, glm::vec3 instancePosition)
{
    auto object = std::make_unique<GameObject>(glm::vec3(1.0f), instancePosition, glm::vec3(0.0f));
    object->assetId = assetId;
    object->name = assetId;
    gameObjects.push_back(std::move(object));
    selectedInstance = static_cast<int>(gameObjects.size()) - 1;
}

void Sandbox::select_model_from_viewport_point(glm::vec2 normalizedPoint, float aspect)
{
    if (gameObjects.empty() || aspect <= 0.0f)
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
    for (int i = 0; i < static_cast<int>(gameObjects.size()); ++i)
    {
        const auto &object = gameObjects[i];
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
    selectedInstance = nearest;
}

void Sandbox::manipulate_selected_model(float x, float y, float width, float height)
{
    if (selectedInstance < 0 || selectedInstance >= static_cast<int>(gameObjects.size()) ||
        width <= 0.0f || height <= 0.0f)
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

    GameObject &object = *gameObjects[selectedInstance];
    glm::mat4 model(1.0f);
    model = glm::translate(model, object._position);
    model = glm::rotate(model, object.rotation3D.x, glm::vec3(1.0f, 0.0f, 0.0f));
    model = glm::rotate(model, object.rotation3D.y, glm::vec3(0.0f, 1.0f, 0.0f));
    model = glm::rotate(model, object.rotation3D.z, glm::vec3(0.0f, 0.0f, 1.0f));
    model = glm::scale(model, object._scale);

    ImGuizmo::SetDrawlist(ImGui::GetWindowDrawList());
    ImGuizmo::SetRect(x, y, width, height);
    ImGuizmo::OPERATION operation = ImGuizmo::TRANSLATE;
    if (transformTool == SandboxTransformTool::Rotate)
        operation = ImGuizmo::ROTATE;
    else if (transformTool == SandboxTransformTool::Scale)
        operation = ImGuizmo::SCALE;

    float snap[3] = {translationSnap, translationSnap, translationSnap};
    if (transformTool == SandboxTransformTool::Rotate)
        snap[0] = snap[1] = snap[2] = 15.0f;
    else if (transformTool == SandboxTransformTool::Scale)
        snap[0] = snap[1] = snap[2] = 0.1f;
    if (ImGuizmo::Manipulate(glm::value_ptr(view), glm::value_ptr(projection), operation,
                             ImGuizmo::WORLD, glm::value_ptr(model), nullptr,
                             snappingEnabled ? snap : nullptr))
    {
        float translation[3];
        float rotationDegrees[3];
        float scale[3];
        ImGuizmo::DecomposeMatrixToComponents(glm::value_ptr(model), translation, rotationDegrees, scale);
        object._position = glm::vec3(translation[0], translation[1], translation[2]);
        object.rotation3D = glm::radians(glm::vec3(rotationDegrees[0], rotationDegrees[1], rotationDegrees[2]));
        object._scale = glm::vec3(scale[0], scale[1], scale[2]);
    }
}

void Sandbox::show(float deltaTime)
{
    glDisable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);

    glfwSetScrollCallback(window, scroll_callback);

    const bool looking = glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS;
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

    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS)
    {
        position += direction * deltaTime * speed;
    }
    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS)
    {
        position -= direction * deltaTime * speed;
    }
    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS)
    {
        position += right * deltaTime * speed;
    }
    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS)
    {
        position -= right * deltaTime * speed;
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

    Shader shader = ResourceManager::getShader("cube");
    shader.use();
    glm::vec3 lightPosition(4.0f, 4.0f, 4.0f);
    shader.setVector3f("LightPositionWorldSpace", lightPosition);

    shader.setMatrix4("View", view);

    for (const auto &object : gameObjects)
    {
        const auto meshIt = ResourceManager::Meshes.find(object->assetId);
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
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
}
