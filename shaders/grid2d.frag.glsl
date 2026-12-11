#version 330 core

in vec2 WorldPosition;
out vec4 FragColor;

uniform float GridStep;

float gridLines(vec2 coordinate, float spacing)
{
    vec2 cell = coordinate / spacing;
    vec2 derivative = max(fwidth(cell), vec2(0.0001));
    vec2 distanceToLine = abs(fract(cell - 0.5) - 0.5) / derivative;
    return 1.0 - min(min(distanceToLine.x, distanceToLine.y), 1.0);
}

float axisLine(float coordinate)
{
    float width = max(fwidth(coordinate), 0.0001);
    return 1.0 - smoothstep(width * 0.5, width * 1.5, abs(coordinate));
}

void main()
{
    float minorGrid = gridLines(WorldPosition, GridStep);
    float majorGrid = gridLines(WorldPosition, GridStep * 10.0);
    vec3 color = mix(vec3(0.20, 0.22, 0.25), vec3(0.38, 0.40, 0.44), majorGrid);
    color = mix(color, vec3(0.82, 0.20, 0.18), axisLine(WorldPosition.y));
    color = mix(color, vec3(0.20, 0.42, 0.88), axisLine(WorldPosition.x));
    float alpha = clamp(minorGrid * 0.36 + majorGrid * 0.42, 0.0, 0.72);
    alpha = max(alpha, max(axisLine(WorldPosition.y), axisLine(WorldPosition.x)) * 0.9);
    if (alpha < 0.01)
        discard;
    FragColor = vec4(color, alpha);
}
