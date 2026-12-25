#version 460 core

layout (rgba8, binding=0) uniform image3D u_VoxelGrid;
layout (rgba8, binding=1) uniform image3D u_VoxelNormal;

in vec3 g_WorldPos;
in vec3 g_WorldNormal;
in vec2 g_TexCoords;

uniform vec3 u_GridMin;
uniform vec3 u_GridMax;
uniform int  u_VoxelResolution;

struct Material{
    sampler2D _texture_diffuse;
    sampler2D _texture_roughness;
    sampler2D _texture_metalness;
    vec3 _base_color;
    float _metalness;
    float _roughness;
    int _has_diffuse_map;
    int _has_roughness_map;
    int _has_metalness_map;
};

uniform Material u_Material;

void main(){
    vec3 normalizedPos = (g_WorldPos - u_GridMin) / (u_GridMax - u_GridMin);
    // Discard fragments outside the voxel bounding box
    if (any(lessThan(normalizedPos, vec3(0.0))) || any(greaterThanEqual(normalizedPos, vec3(1.0)))) {
        return;
    }

    ivec3 voxelCoord = ivec3(normalizedPos * float(u_VoxelResolution));

    vec3 albedo = u_Material._has_diffuse_map != 0
    ? texture(u_Material._texture_diffuse, g_TexCoords).rgb
    : u_Material._base_color;

    vec3 encodedNormal = normalize(g_WorldNormal) * 0.5 + 0.5;

    imageStore(u_VoxelGrid, voxelCoord, vec4(albedo, 1.0));
    imageStore(u_VoxelNormal, voxelCoord, vec4(encodedNormal, 1.0));
}
