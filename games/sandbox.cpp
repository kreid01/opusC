#include "sandbox.h"
#include "resource_manager.h"
#include <glm/gtc/matrix_transform.hpp>
#include <glm/glm.hpp>
#include <glad/glad.h>
#include <GLFW/glfw3.h>

extern GLFWwindow *window;

float mouseWheel = 0.0f;

void scroll_callback(GLFWwindow *window, double xoffset, double yoffset)
{
    mouseWheel += static_cast<float>(yoffset);
}

void Sandbox::show(float deltaTime)
{
    glDisable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);

    glfwSetScrollCallback(window, scroll_callback);

    Mesh mesh = ResourceManager::getMesh("space");
    Shader shader = ResourceManager::getShader("cube");
    shader.use();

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

    glm::vec3 lightPosition(4.0f, 4.0f, 4.0f);
    shader.setVector3f("LightPositionWorldSpace", lightPosition);

    shader.setMatrix4("MVP", projection * view * model);
    shader.setMatrix4("Model", model);
    shader.setMatrix4("View", view);

    mesh.draw();
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
}
