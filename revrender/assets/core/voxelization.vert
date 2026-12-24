#version 460 core

layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aTexCoords;


uniform mat4 u_Model;

out vec3 v_WorldPos;
out vec3 v_WorldNormal;
out vec2 v_TexCoords;

void main(){
    vec4 worldpos = u_Model * vec4(aPos, 1.0);
    v_WorldPos = worldpos.xyz;
    v_WorldNormal = mat3(transpose(inverse(u_Model))) * aNormal;
    v_TexCoords   = aTexCoords;
    gl_Position = worldpos;
}
