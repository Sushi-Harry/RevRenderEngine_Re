#version 460 core
out vec4 FragColor;
in vec2 u_TexCoords;

layout (binding = 0) uniform sampler2D u_SceneTexture;
uniform float u_FilterRadius; // e.g. 0.005

void main() {
    float x = u_FilterRadius;
    float y = u_FilterRadius;

    vec3 a = texture(u_SceneTexture, u_TexCoords + vec2(-x,  y)).rgb;
    vec3 b = texture(u_SceneTexture, u_TexCoords + vec2( 0,  y)).rgb;
    vec3 c = texture(u_SceneTexture, u_TexCoords + vec2( x,  y)).rgb;

    vec3 d = texture(u_SceneTexture, u_TexCoords + vec2(-x,  0)).rgb;
    vec3 e = texture(u_SceneTexture, u_TexCoords + vec2( 0,  0)).rgb;
    vec3 f = texture(u_SceneTexture, u_TexCoords + vec2( x,  0)).rgb;

    vec3 g = texture(u_SceneTexture, u_TexCoords + vec2(-x, -y)).rgb;
    vec3 h = texture(u_SceneTexture, u_TexCoords + vec2( 0, -y)).rgb;
    vec3 i = texture(u_SceneTexture, u_TexCoords + vec2( x, -y)).rgb;

    vec3 upsample = e * 4.0;
    upsample += (b + d + f + h) * 2.0;
    upsample += (a + c + g + i);
    upsample *= (1.0 / 16.0);

    FragColor = vec4(upsample, 1.0);
}
