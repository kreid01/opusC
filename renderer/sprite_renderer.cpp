#include <glad/glad.h>
#include <glm/gtc/matrix_transform.hpp>

#include "sprite_renderer.h"
#include "resource_manager.h"
#include "object.h"
#include <algorithm>
#include <cmath>

SpriteRenderer::SpriteRenderer(Shader &shader)
    : shader(shader), quadVAO(0)
{
    this->initRenderData();
}

void SpriteRenderer::initRenderData()
{
    unsigned int VBO;
    float vertices[] = {
        0.0f, 1.0f, 0.0f, 1.0f,
        1.0f, 0.0f, 1.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 0.0f,

        0.0f, 1.0f, 0.0f, 1.0f,
        1.0f, 1.0f, 1.0f, 1.0f,
        1.0f, 0.0f, 1.0f, 0.0f};

    glGenVertexArrays(1, &this->quadVAO);
    glGenBuffers(1, &VBO);

    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);

    glBindVertexArray(this->quadVAO);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void *)0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);
}

void SpriteRenderer::DrawSprite(Texture2D &texture, GameObject &object)
{
    this->shader.use();
    glm::vec4 uv = object.useSpriteUV ? object.spriteUV : glm::vec4(0.0f, 0.0f, 1.0f, 1.0f);
    glm::vec3 drawScale = object._scale;
    float trimX = 0.0f;
    float trimY = 0.0f;
    const SpriteAnimationClip *activeClip = nullptr;
    if (!object.animationClips.empty())
    {
        const auto found = std::find_if(object.animationClips.begin(), object.animationClips.end(),
                                        [&](const SpriteAnimationClip &clip)
                                        { return clip.name == object.currentAnimation; });
        activeClip = found == object.animationClips.end() ? &object.animationClips.front() : &*found;
    }

    if (texture.Width > 0 && texture.Height > 0 && activeClip != nullptr)
    {
        const int frameCount = std::max(1, activeClip->frameRects.empty()
                                                ? activeClip->frameCount
                                                : static_cast<int>(activeClip->frameRects.size()));
        int frame = static_cast<int>(std::floor(std::max(0.0f, object.animationElapsed) *
                                                std::max(0.0f, activeClip->fps)));
        frame = activeClip->loop ? frame % frameCount : std::min(frame, frameCount - 1);
        if (!activeClip->frameRects.empty())
        {
            const glm::ivec4 rect = activeClip->frameRects[static_cast<std::size_t>(frame)];
            const int canvasWidth = std::max(1, activeClip->canvasWidth);
            const int canvasHeight = std::max(1, activeClip->canvasHeight);
            uv = glm::vec4(static_cast<float>(rect.x) / texture.Width,
                           static_cast<float>(rect.y) / texture.Height,
                           static_cast<float>(rect.z) / texture.Width,
                           static_cast<float>(rect.w) / texture.Height);
            const float widthFactor = static_cast<float>(rect.z) / canvasWidth;
            const float heightFactor = static_cast<float>(rect.w) / canvasHeight;
            trimX = (1.0f - widthFactor) * 0.5f;
            trimY = 1.0f - heightFactor;
            drawScale = glm::vec3(object._scale.x * widthFactor,
                                  object._scale.y * heightFactor, object._scale.z);
        }
        else if (activeClip->frameWidth > 0 && activeClip->frameHeight > 0)
        {
            const int absoluteFrame = std::max(0, activeClip->startFrame) + frame;
            const int columns = std::max(1, activeClip->columns);
            const int frameColumn = absoluteFrame % columns;
            const int frameRow = absoluteFrame / columns;
            const float left = static_cast<float>(activeClip->margin + frameColumn *
                                                  (activeClip->frameWidth + activeClip->spacing)) /
                               static_cast<float>(texture.Width);
            const float top = static_cast<float>(activeClip->margin + frameRow *
                                                 (activeClip->frameHeight + activeClip->spacing)) /
                              static_cast<float>(texture.Height);
            uv = glm::vec4(left, top,
                           static_cast<float>(activeClip->frameWidth) / texture.Width,
                           static_cast<float>(activeClip->frameHeight) / texture.Height);
        }
    }
    else if (object.spriteAnimated && texture.Width > 0 && texture.Height > 0)
    {
        const int frameCount = std::max(1, object.animationFrameCount);
        int frame = static_cast<int>(std::floor(std::max(0.0f, object.animationElapsed) *
                                                std::max(0.0f, object.animationFPS)));
        frame = object.animationLoop ? frame % frameCount : std::min(frame, frameCount - 1);
        if (!object.animationFrameRects.empty())
        {
            const int frameIndex = std::clamp(frame, 0, static_cast<int>(object.animationFrameRects.size()) - 1);
            const glm::ivec4 rect = object.animationFrameRects[frameIndex];
            const int canvasWidth = std::max(1, object.animationFrameWidth);
            const int canvasHeight = std::max(1, object.animationFrameHeight);
            uv = glm::vec4(static_cast<float>(rect.x) / texture.Width,
                           static_cast<float>(rect.y) / texture.Height,
                           static_cast<float>(rect.z) / texture.Width,
                           static_cast<float>(rect.w) / texture.Height);
            const float widthFactor = static_cast<float>(rect.z) / canvasWidth;
            const float heightFactor = static_cast<float>(rect.w) / canvasHeight;
            trimX = (1.0f - widthFactor) * 0.5f;
            trimY = 1.0f - heightFactor;
            drawScale = glm::vec3(object._scale.x * widthFactor,
                                  object._scale.y * heightFactor, object._scale.z);
        }
        else if (object.animationFrameWidth > 0 && object.animationFrameHeight > 0)
        {
            const int absoluteFrame = std::max(0, object.animationStartFrame) + frame;
            const int columns = std::max(1, object.animationColumns);
            const int frameColumn = absoluteFrame % columns;
            const int frameRow = absoluteFrame / columns;
            const float left = static_cast<float>(object.animationMargin + frameColumn *
                                                  (object.animationFrameWidth + object.animationSpacing)) /
                               static_cast<float>(texture.Width);
            const float top = static_cast<float>(object.animationMargin + frameRow *
                                                 (object.animationFrameHeight + object.animationSpacing)) /
                              static_cast<float>(texture.Height);
            uv = glm::vec4(left, top,
                           static_cast<float>(object.animationFrameWidth) / texture.Width,
                           static_cast<float>(object.animationFrameHeight) / texture.Height);
        }
    }

    glm::mat4 model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(object._position.x + 0.5f * object._scale.x,
                                            object._position.y + 0.5f * object._scale.y,
                                            object._position.z));
    model = glm::rotate(model, glm::radians(object.rotate), glm::vec3(0.0f, 0.0f, 1.0f));
    model = glm::translate(model, glm::vec3(-0.5f * object._scale.x + object._scale.x * trimX,
                                            -0.5f * object._scale.y + object._scale.y * trimY, 0.0f));
    model = glm::scale(model, drawScale);

    this->shader.setMatrix4("model", model);
    this->shader.setBool("flipX", object.flipped);
    this->shader.setVector3f("spriteColor", object.colour);
    this->shader.setFloat("flashAmount", object.flashAmount);

    this->shader.setVector4f("spriteUV", uv);

    glActiveTexture(GL_TEXTURE0);
    texture.Bind();

    glBindVertexArray(this->quadVAO);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glBindVertexArray(0);
}

void SpriteRenderer::DrawSolidSprite(GameObject &object)
{
    if (whiteTexture.ID == 0)
    {
        unsigned char pixel[4] = {255, 255, 255, 255};
        whiteTexture.Generate(1, 1, pixel);
    }
    DrawSprite(whiteTexture, object);
}

void SpriteRenderer::SetProjection(const glm::mat4 &projection)
{
    this->shader.use();
    this->shader.setMatrix4("projection", projection);
}

SpriteRenderer::~SpriteRenderer()
{
    glDeleteVertexArrays(1, &this->quadVAO);
    if (whiteTexture.ID != 0)
        glDeleteTextures(1, &whiteTexture.ID);
}
