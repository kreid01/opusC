#version 330 core
in vec2 TexCoords;
out vec4 color;

uniform sampler2D image;
uniform vec3 spriteColor;
uniform float flashAmount;

void main() {
    vec4 sampled = vec4(spriteColor, 1.0) * texture(image, TexCoords);
    sampled.rgb = mix(sampled.rgb, vec3(1.0), clamp(flashAmount, 0.0, 1.0));
    color = sampled;
}
