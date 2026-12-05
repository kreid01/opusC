#pragma once

#include <iostream>
#include <glad/glad.h>
#include <optional>
#include <vector>

class Mesh
{
public:
    unsigned int VAO = 0;
    unsigned int VBO = 0;
    unsigned int EBO = 0;
    unsigned int colorVBO = 0;

    GLsizei vertexCount = 0;
    GLsizei indexCount = 0;

    bool indexed = false;
    bool hasColours = false;

    Mesh(
        const std::vector<float> &vertices,
        const std::optional<std::vector<unsigned int>> &indices = std::nullopt,
        const std::optional<std::vector<float>> &colours = std::nullopt)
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
