#version 460 core
layout (rgba8, binding = 0) readonly uniform image3D u_RadianceGrid;

in vec3 v_Color;
flat in ivec3 v_VoxelCoord;
out vec4 FragColor;


void main() {
    vec3 radiance = imageLoad(u_RadianceGrid, v_VoxelCoord).rgb;
    FragColor = vec4(radiance, 1.0);
}
