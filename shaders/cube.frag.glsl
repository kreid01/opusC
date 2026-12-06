#version 330 core

in vec3 VertexColor;
in vec3 NormalCameraSpace;
in vec3 LightDirectionCameraSpace;
in float Distance;

out vec4 FragColor;

void main() {
    vec3 n = normalize(NormalCameraSpace);
    vec3 l = normalize(LightDirectionCameraSpace);

    float cosTheta = clamp(dot(n, l), 0.0, 1.0);

    float attenuation = 60.0 / (Distance * Distance);

    vec3 ambient = 0.15 * VertexColor;
    vec3 diffuse = VertexColor * vec3(1.0) * attenuation * cosTheta;

    FragColor = vec4(ambient + diffuse, 1.0);
}
