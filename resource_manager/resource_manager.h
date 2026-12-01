#pragma once

#include <map>
#include "shader.h"
#include "texture.h"
#include "sprite_renderer.h"

class ResourceManager
{
public:
    static std::map<std::string, Texture2D> Textures;
    static std::map<std::string, Shader> Shaders;

    static Shader &loadShader(
        const char *vertexPath,
        const char *fragmentPath,
        const char *name);

    static Shader &getShader(const char *name);

    static Texture2D &loadTexture(
        const char *file,
        bool alpha,
        const char *name);

    static Texture2D &getTexture(const char *name);

    static void clear();
};