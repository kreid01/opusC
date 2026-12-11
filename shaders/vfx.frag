#version 330 core
in vec2 UV;
out vec4 FragColor;

uniform int effectType;
uniform float timeSeconds;
uniform float speed;
uniform float intensity;
uniform float particleCount;
uniform vec4 primaryColor;
uniform vec4 secondaryColor;

const float PI = 3.14159265359;

float hash21(vec2 p)
{
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

void main()
{
    vec2 p = UV * 2.0 - 1.0;
    float radius = length(p);
    float angle = atan(p.y, p.x);
    float t = timeSeconds * max(0.0, speed);
    float alpha = 0.0;
    vec3 rgb = primaryColor.rgb;

    if (effectType == 0) // Spark Burst
    {
        float rays = pow(max(0.0, 0.5 + 0.5 * cos(angle * max(2.0, particleCount) + t * 0.65)), 13.0);
        float core = 1.0 - smoothstep(0.02, 0.28, radius);
        float trail = rays * (1.0 - smoothstep(0.28, 1.0, radius));
        float pulse = 0.72 + 0.28 * sin(t * 3.0 - radius * 9.0);
        alpha = max(core, trail * pulse) * (1.0 - smoothstep(0.94, 1.0, radius));
        rgb = mix(secondaryColor.rgb, primaryColor.rgb, smoothstep(0.05, 0.8, radius));
    }
    else if (effectType == 1) // Energy Ring
    {
        float ringRadius = 0.56 + 0.06 * sin(t * 2.0);
        float ring = 1.0 - smoothstep(0.035, 0.12, abs(radius - ringRadius));
        float arcs = 0.55 + 0.45 * sin(angle * max(3.0, particleCount) + t * 2.4);
        float core = 1.0 - smoothstep(0.0, 0.2, radius);
        alpha = max(ring * arcs, core * 0.35) * (1.0 - smoothstep(0.92, 1.0, radius));
        rgb = mix(primaryColor.rgb, secondaryColor.rgb, clamp(arcs, 0.0, 1.0));
    }
    else if (effectType == 2) // Procedural Flame
    {
        float y = UV.y;
        float wobble = sin(UV.x * 18.0 + t * 2.0) * 0.055 +
                       sin(UV.x * 37.0 - t * 1.3) * 0.025;
        float width = (0.48 * (1.0 - y) + 0.04) + wobble;
        float body = 1.0 - smoothstep(width - 0.06, width + 0.06, abs(p.x));
        float topFade = 1.0 - smoothstep(0.42, 1.0, y + wobble * 2.0);
        float baseFade = smoothstep(-0.98, -0.52, p.y);
        float noise = hash21(floor(vec2(UV.x * 48.0, UV.y * 22.0 - t * 3.0)));
        alpha = body * topFade * baseFade * (0.72 + noise * 0.28);
        rgb = mix(secondaryColor.rgb, primaryColor.rgb, clamp(y * 1.2, 0.0, 1.0));
    }
    else // Arcane Orb
    {
        float orb = 1.0 - smoothstep(0.55, 0.92, radius);
        float inner = 0.5 + 0.5 * sin(radius * 28.0 - t * 3.0 + sin(angle * 5.0));
        float swirl = 0.5 + 0.5 * sin(angle * max(4.0, particleCount) + radius * 18.0 - t * 1.7);
        alpha = orb * (0.24 + 0.35 * inner + 0.3 * swirl);
        rgb = mix(primaryColor.rgb, secondaryColor.rgb, swirl);
    }

    alpha = clamp(alpha * intensity * primaryColor.a, 0.0, 1.0);
    if (alpha < 0.01)
        discard;
    FragColor = vec4(rgb, alpha);
}
