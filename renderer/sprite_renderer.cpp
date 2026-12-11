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
    glm::mat4 model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(object._position));

    model = glm::translate(model, glm::vec3(0.5f * object._scale.x, 0.5f * object._scale.y, 0.0f));
    model = glm::rotate(model, glm::radians(object.rotate), glm::vec3(0.0f, 0.0f, 1.0f));
    model = glm::translate(model, glm::vec3(-0.5f * object._scale.x, -0.5f * object._scale.y, 0.0f));

    model = glm::scale(model, object._scale);

    this->shader.setMatrix4("model", model);
    this->shader.setBool("flipX", object.flipped);
    this->shader.setVector3f("spriteColor", object.colour);

    glm::vec4 uv = object.useSpriteUV ? object.spriteUV : glm::vec4(0.0f, 0.0f, 1.0f, 1.0f);
    if (object.spriteAnimated && object.animationFrameWidth > 0 && object.animationFrameHeight > 0 &&
        texture.Width > 0 && texture.Height > 0)
    {
        const int columns = std::max(1, object.animationColumns);
        const int frameCount = std::max(1, object.animationFrameCount);
        int frame = static_cast<int>(std::floor(std::max(0.0f, object.animationElapsed) *
                                                std::max(0.0f, object.animationFPS)));
        frame = object.animationLoop ? frame % frameCount : std::min(frame, frameCount - 1);
        const int absoluteFrame = std::max(0, object.animationStartFrame) + frame;
        const int frameColumn = absoluteFrame % columns;
        const int frameRow = absoluteFrame / columns;
        const float left = static_cast<float>(object.animationMargin + frameColumn *
                                              (object.animationFrameWidth + object.animationSpacing)) /
                           static_cast<float>(texture.Width);
        const float top = static_cast<float>(object.animationMargin + frameRow *
                                             (object.animationFrameHeight + object.animationSpacing)) /
                          static_cast<float>(texture.Height);
        uv = glm::vec4(left, top,
                       static_cast<float>(object.animationFrameWidth) / static_cast<float>(texture.Width),
                       static_cast<float>(object.animationFrameHeight) / static_cast<float>(texture.Height));
    }
    this->shader.setVector4f("spriteUV", uv);

    glActiveTexture(GL_TEXTURE0);
    texture.Bind();

    glBindVertexArray(this->quadVAO);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glBindVertexArray(0);
}

void SpriteRenderer::SetProjection(const glm::mat4 &projection)
{
    this->shader.use();
    this->shader.setMatrix4("projection", projection);
}

SpriteRenderer::~SpriteRenderer()
{
    glDeleteVertexArrays(1, &this->quadVAO);
}
