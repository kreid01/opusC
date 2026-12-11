#pragma once

#include <glm/glm.hpp>
#include "shader.h"
#include "texture.h"
#include "object.h"

class SpriteRenderer
{
public:
    SpriteRenderer(Shader &shader);
    ~SpriteRenderer();

    void DrawSprite(Texture2D &texture, GameObject &object);
    void DrawSolidSprite(GameObject &object);
    void SetProjection(const glm::mat4 &projection);

private:
    Shader shader;
    unsigned int quadVAO;
    Texture2D whiteTexture{};

    void initRenderData();
};
