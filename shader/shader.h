#pragma once
#include <iostream>
#include <fstream>
#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <glm/gtc/matrix_transform.hpp>

class Shader
{
private:
    unsigned int _id;
    std::string _name;

public:
    ~Shader() = default;
    Shader(int id, std::string name)
    {
        _id = id;
        _name = name;
    }

    int get_id() { return _id; }

    void use()
    {
        glUseProgram(this->_id);
    }

    void setInteger(const std::string &name, int value)
    {
        glUniform1i(glGetUniformLocation(_id, name.c_str()), value);
    }

    void setMatrix4(const std::string &name, const glm::mat4 &matrix)
    {
        glUniformMatrix4fv(
            glGetUniformLocation(_id, name.c_str()),
            1,
            GL_FALSE,
            &matrix[0][0]);
    }

    void setVector3f(const std::string &name, const glm::vec3 &value)
    {
        glUniform3f(
            glGetUniformLocation(_id, name.c_str()),
            value.x,
            value.y,
            value.z);
    }

    void setVector4f(const std::string &name, const glm::vec4 &value)
    {
        glUniform4f(
            glGetUniformLocation(_id, name.c_str()),
            value.x,
            value.y,
            value.z,
            value.w);
    }

    void setBool(const std::string &name, bool val)
    {
        glUniform1i(glGetUniformLocation(_id, name.c_str()), (int)val);
    }

    void setFloat(const std::string &name, float value)
    {
        glUniform1f(glGetUniformLocation(_id, name.c_str()), value);
    }
};

class shader_loader
{
public:
    static Shader create_shader_program(std::string vertex_shader_path, std::string fragment_shader_path, std::string shader_name)
    {
        int vertex_shader = shader_loader::get_shader(GL_VERTEX_SHADER, vertex_shader_path);
        int fragment_shader = shader_loader::get_shader(GL_FRAGMENT_SHADER, fragment_shader_path);

        int shader_program = glCreateProgram();

        glAttachShader(shader_program, vertex_shader);
        glAttachShader(shader_program, fragment_shader);
        glLinkProgram(shader_program);

        int success;
        char infoLog[512];
        glGetProgramiv(shader_program, GL_LINK_STATUS, &success);
        if (!success)
        {
            glGetProgramInfoLog(shader_program, 512, NULL, infoLog);
            std::cout << "ERROR::SHADER::LINK_FAILED\n"
                      << infoLog << std::endl;
        }

        glDeleteShader(vertex_shader);
        glDeleteShader(fragment_shader);

        glUseProgram(shader_program);

        return Shader(shader_program, shader_name);
    }

    static int get_shader(GLenum shaderType, std::string shaderFileSource)
    {
        std::string shaderSource = load_shader_as_string(shaderFileSource);

        unsigned int shader;
        shader = glCreateShader(shaderType);

        const char *source = shaderSource.c_str();

        glShaderSource(shader, 1, &source, NULL);
        glCompileShader(shader);

        int success;
        char infoLog[512];
        glGetShaderiv(shader, GL_COMPILE_STATUS, &success);

        if (!success)
        {
            glGetShaderInfoLog(shader, 512, NULL, infoLog);
            std::cout << "ERROR::SHADER::COMPILATION_FAILED\n"
                      << infoLog << std::endl;
        }

        return shader;
    }

private:
    static std::string load_shader_as_string(const std::string filename)
    {
        std::string result = std::string();
        std::string line = std::string();
        std::ifstream shader_file(filename.c_str());

        if (shader_file.is_open())
        {
            while (std::getline(shader_file, line))
            {
                result += line + '\n';
            }

            shader_file.close();
        }

        return result;
    }
};
