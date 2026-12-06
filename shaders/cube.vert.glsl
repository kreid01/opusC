#version 330 core

layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aColor;
layout(location = 2) in vec3 aNormal;

out vec3 VertexColor;
out vec3 LightDirectionCameraSpace;
out vec3 NormalCameraSpace;
out float Distance;

uniform mat4 MVP;
uniform mat4 Model;
uniform mat4 View;

uniform vec3 LightPositionWorldSpace;

void main() {
    VertexColor = aColor;

    gl_Position = MVP * vec4(aPos, 1.0);

    vec3 vertexPositionCameraSpace = (View * Model * vec4(aPos, 1.0)).xyz;

    vec3 LightPositionCameraSpace = (View * vec4(LightPositionWorldSpace, 1.0)).xyz;

    LightDirectionCameraSpace = LightPositionCameraSpace - vertexPositionCameraSpace;

    mat3 normalMatrix = transpose(inverse(mat3(View * Model)));

    Distance = length(LightDirectionCameraSpace);

    NormalCameraSpace = normalMatrix * aNormal;
}
