#version 330 core
layout(location = 0) in vec4 vertex; // <vec2 position, vec2 texCoords>

out vec2 TexCoords;

uniform mat4 model;
uniform mat4 projection;
uniform bool flipX;
uniform vec4 spriteUV;

void main() {
    vec2 uv = vertex.zw;

    if(flipX) {
        uv.x = 1.0 - uv.x;
    }

    TexCoords = spriteUV.xy + uv * spriteUV.zw;

    gl_Position = projection * model * vec4(vertex.xy, 0.0, 1.0);
}
