#include <glad/glad.h>
#include <glm/gtc/matrix_transform.hpp>

#include "sprite_renderer.h"
#include "resource_manager.h"
#include "object.h"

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
