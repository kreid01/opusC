#include "maker2d.h"
#include "prefab.h"
#include "resource_manager.h"
#include "sprite_renderer.h"
#include <memory>
#include <glm/gtc/matrix_transform.hpp>
#include <GLFW/glfw3.h>
#include <glad/glad.h>
#include <algorithm>
#include <cmath>

extern GLFWwindow *window;

namespace
{
float scrollDelta = 0.0f;
double lastMouseX = 0.0;
double lastMouseY = 0.0;

void maker2d_scroll_callback(GLFWwindow *, double, double yoffset)
{
    scrollDelta += static_cast<float>(yoffset);
}
}

glm::vec2 Maker2D::world_position_from_viewport_point(glm::vec2 normalizedPoint, float aspect) const
{
    const float viewHeight = viewHeightPixels / zoom;
    const float viewWidth = viewHeight * aspect;
    return cameraPosition + glm::vec2((normalizedPoint.x - 0.5f) * viewWidth,
                                      (normalizedPoint.y - 0.5f) * viewHeight);
}

void Maker2D::add_sprite(const std::string &assetId, glm::vec2 centerPosition)
{
    auto texture = ResourceManager::Textures.find(assetId);
    if (texture == ResourceManager::Textures.end())
        return;

    const glm::vec3 size(static_cast<float>(texture->second.Width),
                         static_cast<float>(texture->second.Height), 0.0f);
    auto object = std::make_unique<GameObject>(
        size,
        glm::vec3(centerPosition.x - size.x * 0.5f,
                  centerPosition.y - size.y * 0.5f, 0.0f));
    object->assetId = assetId;
    object->texture = assetId;
    object->name = assetId;
    add_game_object(std::move(object));
}

void Maker2D::add_vfx_instance(const VFX::Preset &preset, glm::vec2 centerPosition)
{
    auto object = std::make_unique<GameObject>(
        glm::vec3(160.0f * preset.size, 160.0f * preset.size, 0.0f),
        glm::vec3(centerPosition.x, centerPosition.y, 0.0f));
    object->name = preset.name;
    object->vfxPreset = preset.name;
    add_game_object(std::move(object));
}

void Maker2D::select_sprite_from_viewport_point(glm::vec2 normalizedPoint, float aspect)
{
    const glm::vec2 point = world_position_from_viewport_point(normalizedPoint, aspect);
    selected_object() = -1;
    for (int i = static_cast<int>(objects().size()) - 1; i >= 0; --i)
    {
        const GameObject &object = *objects()[i];
        const float left = std::min(object._position.x, object._position.x + object._scale.x);
        const float right = std::max(object._position.x, object._position.x + object._scale.x);
        const float top = std::min(object._position.y, object._position.y + object._scale.y);
        const float bottom = std::max(object._position.y, object._position.y + object._scale.y);
        if (point.x >= left && point.x <= right && point.y >= top && point.y <= bottom)
        {
            selected_object() = i;
            return;
        }
    }
}

void Maker2D::manipulate_selected_sprite(float x, float y, float width, float height)
{
    if (width <= 0.0f || height <= 0.0f)
        return;
    const float viewHeight = viewHeightPixels / zoom;
    const float viewWidth = viewHeight * width / height;
    const glm::mat4 view = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 0.0f, -10.0f));
    const glm::mat4 projection = glm::ortho(
        cameraPosition.x - viewWidth * 0.5f, cameraPosition.x + viewWidth * 0.5f,
        cameraPosition.y + viewHeight * 0.5f, cameraPosition.y - viewHeight * 0.5f,
        0.1f, 100.0f);
    manipulate_selected_object(x, y, width, height, view, projection, true);
}

void Maker2D::draw_hitbox_overlays(float x, float y, float width, float height)
{
    if (width <= 0.0f || height <= 0.0f)
        return;

    const float viewHeight = viewHeightPixels / zoom;
    const float viewWidth = viewHeight * width / height;
    const glm::mat4 view = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 0.0f, -10.0f));
    const glm::mat4 projection = glm::ortho(
        cameraPosition.x - viewWidth * 0.5f, cameraPosition.x + viewWidth * 0.5f,
        cameraPosition.y + viewHeight * 0.5f, cameraPosition.y - viewHeight * 0.5f,
        0.1f, 100.0f);
    MakerScene::draw_hitbox_overlays(x, y, width, height, view, projection, true);
}

void Maker2D::show(float deltaTime)
{
    glfwSetScrollCallback(window, maker2d_scroll_callback);
    glDisable(GL_CULL_FACE);
    glDisable(GL_DEPTH_TEST);
    if (scrollDelta != 0.0f)
    {
        zoom = glm::clamp(zoom * std::pow(1.15f, scrollDelta), 0.1f, 8.0f);
        scrollDelta = 0.0f;
    }

    double mouseX = 0.0;
    double mouseY = 0.0;
    glfwGetCursorPos(window, &mouseX, &mouseY);
    if (glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_MIDDLE) == GLFW_PRESS)
    {
        if (mouseInitialized)
        {
            int windowWidth = 1;
            int windowHeight = 1;
            int framebufferWidth = 1;
            int framebufferHeight = 1;
            glfwGetWindowSize(window, &windowWidth, &windowHeight);
            glfwGetFramebufferSize(window, &framebufferWidth, &framebufferHeight);
            const float dpiX = static_cast<float>(framebufferWidth) / windowWidth;
            const float dpiY = static_cast<float>(framebufferHeight) / windowHeight;
            const float viewHeight = framebufferHeight / zoom;
            const float viewWidth = framebufferWidth / zoom;
            cameraPosition.x -= static_cast<float>(mouseX - lastMouseX) * dpiX * viewWidth / framebufferWidth;
            cameraPosition.y -= static_cast<float>(mouseY - lastMouseY) * dpiY * viewHeight / framebufferHeight;
        }
        mouseInitialized = true;
    }
    else
    {
        mouseInitialized = false;
    }
    lastMouseX = mouseX;
    lastMouseY = mouseY;

    GLint viewport[4];
    glGetIntegerv(GL_VIEWPORT, viewport);
    const float width = static_cast<float>(viewport[2]);
    const float height = static_cast<float>(viewport[3]);
    if (width <= 0.0f || height <= 0.0f)
        return;

    if (!spriteRenderer)
    {
        Shader &spriteShader = ResourceManager::getShader("maker2d_sprite");
        spriteShader.setInteger("image", 0);
        spriteRenderer = std::make_unique<SpriteRenderer>(spriteShader);
    }
    if (vfxLibrary != nullptr && !vfxRenderer)
        vfxRenderer = std::make_unique<VFX::Renderer>(ResourceManager::getShader("vfx"));

    viewWidthPixels = width;
    viewHeightPixels = height;
    const float viewHeight = height / zoom;
    const float viewWidth = width / zoom;
    const float halfW = viewWidth * 0.5f;
    const float halfH = viewHeight * 0.5f;
    const glm::mat4 view = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 0.0f, -10.0f));
    const glm::mat4 projection = glm::ortho(
        cameraPosition.x - halfW, cameraPosition.x + halfW,
        cameraPosition.y + halfH, cameraPosition.y - halfH,
        0.1f, 100.0f);

    static Mesh gridMesh{std::vector<float>{
        -100000.0f, -100000.0f, -0.5f,
         100000.0f, -100000.0f, -0.5f,
         100000.0f,  100000.0f, -0.5f,
        -100000.0f, -100000.0f, -0.5f,
         100000.0f,  100000.0f, -0.5f,
        -100000.0f,  100000.0f, -0.5f}};
    Shader grid = ResourceManager::getShader("grid2d");
    grid.use();
    grid.setMatrix4("MVP", projection * view);
    grid.setVector3f("CameraPosition", glm::vec3(cameraPosition, 0.0f));
    grid.setFloat("GridStep", snapStep);
    gridMesh.draw();

    spriteRenderer->SetProjection(projection * view);
    for (auto &object : objects())
    {
        if (object->runtimeHidden)
            continue;
        // VFX emitters share the per-object elapsed clock with sprite
        // animations. The editor passes zero delta while stopped or paused,
        // so procedural effects only advance during scene preview/play.
        if (((object->spriteAnimated && object->animationClips.empty()) ||
             !object->vfxPreset.empty()) && deltaTime > 0.0f)
            object->animationElapsed += deltaTime;
        if (vfxLibrary != nullptr && vfxRenderer && !object->vfxPreset.empty())
        {
            if (const VFX::Preset *preset = vfxLibrary->find(object->vfxPreset))
            {
                vfxRenderer->draw(projection * view, *object, *preset, object->animationElapsed);
                continue;
            }
        }
        GameObject properties = Prefabs::resolved_properties(scene(), *object);
        if (!properties.animationClips.empty())
        {
            const auto activeClip = std::find_if(properties.animationClips.begin(), properties.animationClips.end(),
                                                 [&](const SpriteAnimationClip &clip)
                                                 { return clip.name == properties.currentAnimation; });
            if (activeClip != properties.animationClips.end() && !activeClip->assetId.empty())
                properties.texture = activeClip->assetId;
        }
        auto texture = ResourceManager::Textures.find(properties.texture);
        if (texture != ResourceManager::Textures.end())
            spriteRenderer->DrawSprite(texture->second, properties);
    }
    for (const RuntimeProjectileVisual &visual : runtimeProjectiles)
    {
        GameObject projectile(visual.size, visual.position);
        projectile.colour = visual.tint;
        const auto texture = ResourceManager::Textures.find(visual.spriteAssetId);
        if (!visual.spriteAssetId.empty() && texture != ResourceManager::Textures.end())
            spriteRenderer->DrawSprite(texture->second, projectile);
        else
            spriteRenderer->DrawSolidSprite(projectile);
    }
    for (auto effect = transientVfx.begin(); effect != transientVfx.end();)
    {
        if (deltaTime > 0.0f)
            effect->elapsed += deltaTime;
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
                const glm::vec3 size(std::max(24.0f, effect->scale.x * multiplier),
                                     std::max(24.0f, effect->scale.y * multiplier), 0.0f);
                GameObject instance(size,
                    glm::vec3(effect->position.x - size.x * 0.5f,
                              effect->position.y - size.y * 0.5f, effect->position.z));
                vfxRenderer->draw(projection * view, instance, *preset, effect->elapsed);
            }
        }
        ++effect;
    }
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
}
