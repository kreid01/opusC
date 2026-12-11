#pragma once

#include <iostream>
#include <glad/glad.h>
#include <glm/glm.hpp>
#include <optional>
#include <vector>
#include <cstdio>
#include <cstring>
#include <string>
#include <fstream>
#include <sstream>

inline bool loadOBJ(
    const char *path,
    std::vector<glm::vec3> &out_vertices,
    std::vector<glm::vec2> &out_uvs,
    std::vector<glm::vec3> &out_normals)
{
    struct FaceVertex
    {
        int vertex = 0;
        int uv = 0;
        int normal = 0;
    };

    std::vector<glm::vec3> temp_vertices;
    std::vector<glm::vec2> temp_uvs;
    std::vector<glm::vec3> temp_normals;

    out_vertices.clear();
    out_uvs.clear();
    out_normals.clear();

    std::ifstream file(path);
    if (!file.is_open())
    {
        std::cerr << "Impossible to open OBJ file: " << path << std::endl;
        return false;
    }

    auto resolveIndex = [](int index, size_t count, size_t &resolved)
    {
        if (index == 0)
            return false;
        const long long candidate = index > 0
                                       ? static_cast<long long>(index) - 1
                                       : static_cast<long long>(count) + index;
        if (candidate < 0 || candidate >= static_cast<long long>(count))
            return false;
        resolved = static_cast<size_t>(candidate);
        return true;
    };

    std::string line;
    while (std::getline(file, line))
    {
        std::istringstream lineStream(line);
        std::string header;
        lineStream >> header;

        if (header.empty() || header[0] == '#')
            continue;

        if (header == "v")
        {
            glm::vec3 vertex;
            if (!(lineStream >> vertex.x >> vertex.y >> vertex.z))
                return false;
            temp_vertices.push_back(vertex);
        }
        else if (header == "vn")
        {
            glm::vec3 normal;
            if (!(lineStream >> normal.x >> normal.y >> normal.z))
                return false;
            temp_normals.push_back(normal);
        }
        else if (header == "vt")
        {
            glm::vec2 uv;
            if (!(lineStream >> uv.x >> uv.y))
                return false;
            temp_uvs.push_back(uv);
        }
        else if (header == "f")
        {
            std::vector<FaceVertex> face;
            std::string token;
            while (lineStream >> token)
            {
                if (token[0] == '#')
                    break;

                FaceVertex index;
                const size_t firstSlash = token.find('/');
                const size_t secondSlash = firstSlash == std::string::npos
                                               ? std::string::npos
                                               : token.find('/', firstSlash + 1);
                try
                {
                    index.vertex = std::stoi(token.substr(0, firstSlash));
                    if (firstSlash != std::string::npos && secondSlash != firstSlash + 1)
                        index.uv = std::stoi(token.substr(firstSlash + 1,
                                                           secondSlash == std::string::npos
                                                               ? std::string::npos
                                                               : secondSlash - firstSlash - 1));
                    if (secondSlash != std::string::npos && secondSlash + 1 < token.size())
                        index.normal = std::stoi(token.substr(secondSlash + 1));
                }
                catch (const std::exception &)
                {
                    return false;
                }
                face.push_back(index);
            }

            if (face.size() < 3)
                return false;

            for (size_t corner = 1; corner + 1 < face.size(); ++corner)
            {
                const FaceVertex triangle[] = {face[0], face[corner], face[corner + 1]};
                glm::vec3 positions[3];
                glm::vec3 triangleNormals[3];
                glm::vec2 triangleUvs[3]{};
                bool hasAllNormals = true;

                for (int i = 0; i < 3; ++i)
                {
                    size_t vertexIndex = 0;
                    if (!resolveIndex(triangle[i].vertex, temp_vertices.size(), vertexIndex))
                        return false;
                    positions[i] = temp_vertices[vertexIndex];

                    if (triangle[i].uv != 0)
                    {
                        size_t uvIndex = 0;
                        if (!resolveIndex(triangle[i].uv, temp_uvs.size(), uvIndex))
                            return false;
                        triangleUvs[i] = temp_uvs[uvIndex];
                    }

                    if (triangle[i].normal != 0)
                    {
                        size_t normalIndex = 0;
                        if (!resolveIndex(triangle[i].normal, temp_normals.size(), normalIndex))
                            return false;
                        triangleNormals[i] = glm::normalize(temp_normals[normalIndex]);
                    }
                    else
                    {
                        hasAllNormals = false;
                    }
                }

                if (!hasAllNormals)
                {
                    const glm::vec3 faceNormal = glm::normalize(glm::cross(
                        positions[1] - positions[0], positions[2] - positions[0]));
                    triangleNormals[0] = faceNormal;
                    triangleNormals[1] = faceNormal;
                    triangleNormals[2] = faceNormal;
                }

                for (int i = 0; i < 3; ++i)
                {
                    out_vertices.push_back(positions[i]);
                    out_uvs.push_back(triangleUvs[i]);
                    out_normals.push_back(triangleNormals[i]);
                }
            }
        }
    }

    return !out_vertices.empty();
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
