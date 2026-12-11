#version 330 core

layout(location = 0) in vec3 aPos;

uniform mat4 MVP;
out vec2 WorldPosition;

void main()
{
    WorldPosition = aPos.xy;
    gl_Position = MVP * vec4(aPos, 1.0);
}
