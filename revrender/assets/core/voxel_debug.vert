#version 460 core
layout (location = 0) in vec3 aPos;

struct PackedVoxel {
    ivec4 coord;
    vec4 albedo;
    vec4 normal;
};

layout (std430, binding = 1) readonly buffer VoxelSSBO {
    PackedVoxel voxels[];
};

uniform mat4 u_ViewProjection;
uniform vec3 u_GridMin;
uniform vec3 u_GridMax;
uniform int  u_VoxelResolution;

out vec3 v_Color;
flat out ivec3 v_VoxelCoord;

void main() {
    PackedVoxel v = voxels[gl_InstanceID];
    vec3 gridSize = u_GridMax - u_GridMin;
    vec3 voxelSize = gridSize / float(u_VoxelResolution);

    // Place cube at the center of the voxel cell
    vec3 voxelCenter = u_GridMin + (vec3(v.coord.xyz) + 0.5) * voxelSize;
    vec3 worldPos = voxelCenter + aPos * voxelSize;

    v_Color = v.albedo.rgb;
    v_VoxelCoord = v.coord.xyz;
    gl_Position = u_ViewProjection * vec4(worldPos, 1.0);
}
