#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#include "resource_manager.h"
#include "shader.h"
#include "meshes.h"

#include <iostream>
#include <stdexcept>

std::map<std::string, Texture2D> ResourceManager::Textures;
std::map<std::string, Shader> ResourceManager::Shaders;
std::map<std::string, Mesh> ResourceManager::Meshes;

Shader &ResourceManager::loadShader(
    const char *vertexPath,
    const char *fragmentPath,
    const char *name)
{
    Shader shader = shader_loader::create_shader_program(
        vertexPath,
        fragmentPath,
        name);

    Shaders.insert_or_assign(name, shader);

    return Shaders.at(name);
}

Shader &ResourceManager::getShader(const char *name)
{
    return Shaders.at(name);
}

Texture2D &ResourceManager::loadTexture(
    const char *file,
    bool alpha,
    const char *name)
{
    Texture2D texture;

    int width, height, channels;

    unsigned char *data = stbi_load(
        file,
        &width,
        &height,
        &channels,
        alpha ? STBI_rgb_alpha : 0);

    if (!data)
    {
        std::cerr << "Failed to load texture: " << file << '\n';
        throw std::runtime_error("Texture loading failed");
    }

    GLenum format = GL_RGB;

    if (alpha)
    {
        format = GL_RGBA;
    }
    else if (channels == 1)
    {
        format = GL_RED;
    }
    else if (channels == 4)
    {
        format = GL_RGBA;
    }

    texture.Internal_Format = format;
    texture.Image_Format = format;

    texture.Generate(width, height, data);

    stbi_image_free(data);

    Textures[name] = texture;

    return Textures[name];
}

Mesh &ResourceManager::loadMesh(Mesh mesh, const char *name)
{
    auto entry = Meshes.insert_or_assign(name, mesh).first;
    return entry->second;
}

Mesh &ResourceManager::getMesh(const char *name)
{
    return Meshes.at(name);
}

Texture2D &ResourceManager::getTexture(const char *name)
{
    return Textures.at(name);
}

void ResourceManager::clear()
{
    for (auto &texture : Textures)
    {
        glDeleteTextures(1, &texture.second.ID);
    }

    for (auto &shader : Shaders)
    {
        glDeleteProgram(shader.second.get_id());
    }

    Textures.clear();
    Shaders.clear();
}
