#version 450 core
layout (location = 0) in vec3 aPos;

uniform mat4 u_ModelMatrix;
uniform mat4 u_LightSpaceMatrix;

out vec3 vFragPos;

void main() {
    vec4 worldPos = u_ModelMatrix * vec4(aPos, 1.0);
    vFragPos = worldPos.xyz;
    gl_Position = u_LightSpaceMatrix * worldPos;
}
