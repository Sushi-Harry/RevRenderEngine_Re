#version 450 core
in vec3 vFragPos;

uniform vec3 u_LightPos;
uniform float u_FarPlane;

void main() {
    float lightDistance = length(vFragPos - u_LightPos);
    // Map to [0, 1] and write directly to the depth buffer
    gl_FragDepth = lightDistance / u_FarPlane;
}
