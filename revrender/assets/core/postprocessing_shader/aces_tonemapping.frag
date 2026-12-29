#version 460 core

out vec4 FragColor;
in vec2 u_TexCoords;

layout (binding = 0) uniform sampler2D u_SceneTexture;
uniform float u_Exposure;

vec3 ACESFilm(vec3 x) {
    const float a = 2.51;
    const float b = 0.03;
    const float c = 2.43;
    const float d = 0.59;
    const float e = 0.14;
    return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
}

void main() {
    vec3 color = texture(u_SceneTexture, u_TexCoords).rgb;
    color *= u_Exposure;
    color = ACESFilm(color);
    color = pow(color, vec3(1.0 / 2.2));

    FragColor = vec4(color, 1.0);
}
