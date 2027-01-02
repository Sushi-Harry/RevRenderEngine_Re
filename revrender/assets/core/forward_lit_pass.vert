#version 460 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in vec2 aTexCoords;

layout(std140, binding=0) uniform CameraData {
    mat4 u_View;
    mat4 u_Projection;
    mat4 u_ViewProjection;
    vec3 u_ViewPosition;
};

uniform mat4 u_ModelMatrix;

out vec3 v_WorldPos;
out vec3 v_WorldNormal;
out vec2 v_TexCoords;

void main() {
    vec4 worldPos = u_ModelMatrix * vec4(aPos, 1.0);
    v_WorldPos = worldPos.xyz;
    v_WorldNormal = mat3(transpose(inverse(u_ModelMatrix))) * aNormal;
    v_TexCoords = aTexCoords;

    gl_Position = u_ViewProjection * worldPos;
}
