#pragma once

#include <iostream>
#include <glad/glad.h>
#include <glm/glm.hpp>
#include <optional>
#include <vector>
#include <cstdio>
#include <cstring>
#include <string>

inline bool loadOBJ(
    const char *path,
    std::vector<glm::vec3> &out_vertices,
    std::vector<glm::vec2> &out_uvs,
    std::vector<glm::vec3> &out_normals)
{
    std::vector<unsigned int> vertexIndices, uvIndices, normalIndices;
    std::vector<glm::vec3> temp_vertices;
    std::vector<glm::vec2> temp_uvs;
    std::vector<glm::vec3> temp_normals;

    FILE *file = fopen(path, "r");
    if (file == NULL)
    {
        printf("Impossible to open the file !\n");
        return false;
    }

    while (1)
    {
        char lineHeader[128];
        int res = fscanf(file, "%s", lineHeader);
        if (res == EOF)
            break;
        else
        {
            if (strcmp(lineHeader, "v") == 0)
            {
                glm::vec3 vertex;
                fscanf(file, "%f %f %f\n", &vertex.x, &vertex.y, &vertex.z);
                temp_vertices.push_back(vertex);
            }
            else if (strcmp(lineHeader, "vn") == 0)
            {
                glm::vec3 normal;
                fscanf(file, "%f %f %f\n", &normal.x, &normal.y, &normal.z);
                temp_normals.push_back(normal);
            }
            else if (strcmp(lineHeader, "vt") == 0)
            {
                glm::vec2 uv;
                fscanf(file, "%f %f\n", &uv.x, &uv.y);
                temp_uvs.push_back(uv);
            }
            else if (strcmp(lineHeader, "f") == 0)
            {
                unsigned int vertexIndex[3], uvIndex[3], normalIndex[3];
                int matches = fscanf(file, "%u/%u/%u %u/%u/%u %u/%u/%u\n",
                                     &vertexIndex[0], &uvIndex[0], &normalIndex[0],
                                     &vertexIndex[1], &uvIndex[1], &normalIndex[1],
                                     &vertexIndex[2], &uvIndex[2], &normalIndex[2]);
                if (matches != 9)
                {
                    printf("File can't be read by our simple parser : ( Try exporting with other options\n");
                    fclose(file);
                    return false;
                }
                vertexIndices.push_back(vertexIndex[0]);
                vertexIndices.push_back(vertexIndex[1]);
                vertexIndices.push_back(vertexIndex[2]);
                uvIndices.push_back(uvIndex[0]);
                uvIndices.push_back(uvIndex[1]);
                uvIndices.push_back(uvIndex[2]);
                normalIndices.push_back(normalIndex[0]);
                normalIndices.push_back(normalIndex[1]);
                normalIndices.push_back(normalIndex[2]);
            }
        }
    }

    for (unsigned int i = 0; i < vertexIndices.size(); i++)
    {
        unsigned int vertexIndex = vertexIndices[i];
        glm::vec3 vertex = temp_vertices[vertexIndex - 1];
        out_vertices.push_back(vertex);
    }

    for (unsigned int i = 0; i < uvIndices.size(); i++)
    {
        unsigned int uvIndex = uvIndices[i];
        glm::vec2 uv = temp_uvs[uvIndex - 1];
        out_uvs.push_back(uv);
    }

    for (unsigned int i = 0; i < normalIndices.size(); i++)
    {
        unsigned int normalsIndex = normalIndices[i];
        glm::vec3 normal = temp_normals[normalsIndex - 1];
        out_normals.push_back(normal);
    }

    fclose(file);
    return true;
}

class Mesh
{
public:
    unsigned int VAO = 0;
    unsigned int VBO = 0;
    unsigned int EBO = 0;
    unsigned int colorVBO = 0;
    unsigned int uvVBO = 0;
    unsigned int normalVBO = 0;

    GLsizei vertexCount = 0;
    GLsizei indexCount = 0;

    bool indexed = false;
    bool hasColours = false;
    bool hasUVs = false;
    bool hasNormals = false;

    Mesh(
        const std::vector<float> &vertices,
        const std::optional<std::vector<unsigned int>> &indices = std::nullopt,
        const std::optional<std::vector<float>> &colours = std::nullopt,
        const std::optional<std::vector<glm::vec2>> &uvs = std::nullopt,
        const std::optional<std::vector<glm::vec3>> &normals = std::nullopt)
    {
        vertexCount = static_cast<GLsizei>(vertices.size() / 3);

        glGenVertexArrays(1, &VAO);
        glGenBuffers(1, &VBO);

        glBindVertexArray(VAO);

        // Vertex buffer
        glBindBuffer(GL_ARRAY_BUFFER, VBO);

        glBufferData(
            GL_ARRAY_BUFFER,
            vertices.size() * sizeof(float),
            vertices.data(),
            GL_STATIC_DRAW);

        glVertexAttribPointer(
            0, 3, GL_FLOAT, GL_FALSE,
            3 * sizeof(float), nullptr);

        glEnableVertexAttribArray(0);

        // Index buffer
        if (indices.has_value())
        {
            indexed = true;
            indexCount = static_cast<GLsizei>(indices->size());

            glGenBuffers(1, &EBO);
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);

            glBufferData(
                GL_ELEMENT_ARRAY_BUFFER,
                indices->size() * sizeof(unsigned int),
                indices->data(),
                GL_STATIC_DRAW);
        }

        // Colour buffer
        if (colours.has_value())
        {
            hasColours = true;

            glGenBuffers(1, &colorVBO);
            glBindBuffer(GL_ARRAY_BUFFER, colorVBO);

            glBufferData(
                GL_ARRAY_BUFFER,
                colours->size() * sizeof(float),
                colours->data(),
                GL_STATIC_DRAW);

            glVertexAttribPointer(
                1, 3, GL_FLOAT, GL_FALSE,
                3 * sizeof(float), nullptr);

            glEnableVertexAttribArray(1);
        }

        // Texture coordinate buffer: two floats (u, v) per vertex.
        if (uvs.has_value())
        {
            hasUVs = true;

            glGenBuffers(1, &uvVBO);
            glBindBuffer(GL_ARRAY_BUFFER, uvVBO);
            glBufferData(
                GL_ARRAY_BUFFER,
                uvs->size() * sizeof(glm::vec2),
                uvs->data(),
                GL_STATIC_DRAW);

            glVertexAttribPointer(
                3, 2, GL_FLOAT, GL_FALSE,
                sizeof(glm::vec2), nullptr);

            glEnableVertexAttribArray(3);
        }

        // Normal buffer: three floats per vertex, matching aNormal at location 2.
        if (normals.has_value())
        {
            hasNormals = true;

            glGenBuffers(1, &normalVBO);
            glBindBuffer(GL_ARRAY_BUFFER, normalVBO);
            glBufferData(
                GL_ARRAY_BUFFER,
                normals->size() * sizeof(glm::vec3),
                normals->data(),
                GL_STATIC_DRAW);

            glVertexAttribPointer(
                2, 3, GL_FLOAT, GL_FALSE,
                sizeof(glm::vec3), nullptr);

            glEnableVertexAttribArray(2);
        }

        glBindVertexArray(0);
    }

    void draw()
    {
        glBindVertexArray(VAO);

        if (indexed)
        {
            glDrawElements(
                GL_TRIANGLES,
                indexCount,
                GL_UNSIGNED_INT,
                nullptr);
        }
        else
        {
            glDrawArrays(
                GL_TRIANGLES,
                0,
                vertexCount);
        }

        glBindVertexArray(0);
    }
};

inline Mesh get_cube()
{
    std::vector<float> cube_buffer = {
        -1.0f, -1.0f, -1.0f,
        -1.0f, -1.0f, 1.0f,
        -1.0f, 1.0f, 1.0f,
        1.0f, 1.0f, -1.0f,
        -1.0f, -1.0f, -1.0f,
        -1.0f, 1.0f, -1.0f,
        1.0f, -1.0f, 1.0f,
        -1.0f, -1.0f, -1.0f,
        1.0f, -1.0f, -1.0f,
        1.0f, 1.0f, -1.0f,
        1.0f, -1.0f, -1.0f,
        -1.0f, -1.0f, -1.0f,
        -1.0f, -1.0f, -1.0f,
        -1.0f, 1.0f, 1.0f,
        -1.0f, 1.0f, -1.0f,
        1.0f, -1.0f, 1.0f,
        -1.0f, -1.0f, 1.0f,
        -1.0f, -1.0f, -1.0f,
        -1.0f, 1.0f, 1.0f,
        -1.0f, -1.0f, 1.0f,
        1.0f, -1.0f, 1.0f,
        1.0f, 1.0f, 1.0f,
        1.0f, -1.0f, -1.0f,
        1.0f, 1.0f, -1.0f,
        1.0f, -1.0f, -1.0f,
        1.0f, 1.0f, 1.0f,
        1.0f, -1.0f, 1.0f,
        1.0f, 1.0f, 1.0f,
        1.0f, 1.0f, -1.0f,
        -1.0f, 1.0f, -1.0f,
        1.0f, 1.0f, 1.0f,
        -1.0f, 1.0f, -1.0f,
        -1.0f, 1.0f, 1.0f,
        1.0f, 1.0f, 1.0f,
        -1.0f, 1.0f, 1.0f,
        1.0f, -1.0f, 1.0f};

    std::vector<float> cube_colour_buffer = {
        0.583f, 0.771f, 0.014f,
        0.609f, 0.115f, 0.436f,
        0.327f, 0.483f, 0.844f,
        0.822f, 0.569f, 0.201f,
        0.435f, 0.602f, 0.223f,
        0.310f, 0.747f, 0.185f,
        0.597f, 0.770f, 0.761f,
        0.559f, 0.436f, 0.730f,
        0.359f, 0.583f, 0.152f,
        0.483f, 0.596f, 0.789f,
        0.559f, 0.861f, 0.639f,
        0.195f, 0.548f, 0.859f,
        0.014f, 0.184f, 0.576f,
        0.771f, 0.328f, 0.970f,
        0.406f, 0.615f, 0.116f,
        0.676f, 0.977f, 0.133f,
        0.971f, 0.572f, 0.833f,
        0.140f, 0.616f, 0.489f,
        0.997f, 0.513f, 0.064f,
        0.945f, 0.719f, 0.592f,
        0.543f, 0.021f, 0.978f,
        0.279f, 0.317f, 0.505f,
        0.167f, 0.620f, 0.077f,
        0.347f, 0.857f, 0.137f,
        0.055f, 0.953f, 0.042f,
        0.714f, 0.505f, 0.345f,
        0.783f, 0.290f, 0.734f,
        0.722f, 0.645f, 0.174f,
        0.302f, 0.455f, 0.848f,
        0.225f, 0.587f, 0.040f,
        0.517f, 0.713f, 0.338f,
        0.053f, 0.959f, 0.120f,
        0.393f, 0.621f, 0.362f,
        0.673f, 0.211f, 0.457f,
        0.820f, 0.883f, 0.371f,
        0.982f, 0.099f, 0.879f};

    std::vector<glm::vec3> cube_normals;
    cube_normals.reserve(36);
    for (std::size_t i = 0; i < cube_buffer.size(); i += 9)
    {
        const glm::vec3 a(cube_buffer[i], cube_buffer[i + 1], cube_buffer[i + 2]);
        const glm::vec3 b(cube_buffer[i + 3], cube_buffer[i + 4], cube_buffer[i + 5]);
        const glm::vec3 c(cube_buffer[i + 6], cube_buffer[i + 7], cube_buffer[i + 8]);
        const glm::vec3 normal = glm::normalize(glm::cross(b - a, c - a));
        cube_normals.insert(cube_normals.end(), 3, normal);
    }

    return Mesh{cube_buffer, std::nullopt, cube_colour_buffer, std::nullopt, cube_normals};
}

inline Mesh get_square()
{
    std::vector<float> triangle{
        -0.5f, 0.5f, 0.f,
        -0.5f, -0.f, 0.f,
        0.f, 0.f, 0.0f};

    std::vector<float> vertices{
        0.5f, 0.5f, 0.0f,
        0.5f, -0.5f, 0.0f,
        -0.5f, -0.5f, 0.0f,
        -0.5f, 0.5f, 0.0f};

    std::vector<unsigned int> indices{
        0, 1, 3,
        1, 2, 3};

    std::vector<glm::vec2> uvs{
        {1.0f, 1.0f},
        {1.0f, 0.0f},
        {0.0f, 0.0f},
        {0.0f, 1.0f}};

    return Mesh{vertices, indices, std::nullopt, uvs};
}

inline Mesh get_obj_mesh(const char *path)
{
    std::vector<glm::vec3> vertices;
    std::vector<glm::vec2> uvs;
    std::vector<glm::vec3> normals;

    std::vector<float> vertexFloats;
    if (!loadOBJ(path, vertices, uvs, normals))
    {
        std::cerr << "Failed to load OBJ mesh: " << path << std::endl;
        return Mesh{std::vector<float>{}};
    }
    vertexFloats.reserve(vertices.size() * 3);

    for (const glm::vec3 &v : vertices)
    {
        vertexFloats.insert(vertexFloats.end(), {v.x, v.y, v.z});
    }

    std::vector<float> whiteColours(vertices.size() * 3, 1.0f);

    return Mesh{vertexFloats, std::nullopt, whiteColours, uvs, normals};
}
