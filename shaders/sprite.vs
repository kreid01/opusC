#version 330 core
layout(location = 0) in vec4 vertex; // <vec2 position, vec2 texCoords>

out vec2 TexCoords;

uniform mat4 model;
uniform mat4 projection;
uniform bool flipX;

void main() {
    TexCoords = vertex.zw;

    vec2 uv = TexCoords;

    if(flipX) {
        uv.x = 1.0 - uv.x;
    }

    TexCoords = uv;

    gl_Position = projection * model * vec4(vertex.xy, 0.0, 1.0);
}