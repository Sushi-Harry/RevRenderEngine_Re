#version 460 core
out vec4 FragColor;
in vec2 u_TexCoords;

layout (binding = 0) uniform sampler2D u_SceneTexture;
layout (binding = 1) uniform sampler2D u_BloomTexture;
uniform float u_Strength; // e.g. 0.04

void main() {
    vec3 hdrColor   = texture(u_SceneTexture, u_TexCoords).rgb;
    vec3 bloomColor = texture(u_BloomTexture, u_TexCoords).rgb;
    FragColor = vec4(mix(hdrColor, bloomColor, u_Strength), 1.0);
}
