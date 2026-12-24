#version 460 core

layout (triangles) in;
layout (triangle_strip, max_vertices=3) out;

in vec3 v_WorldPos[];
in vec3 v_WorldNormal[];
in vec2 v_TexCoords[];

out vec3 g_WorldPos;
out vec3 g_WorldNormal;
out vec2 g_TexCoords;

uniform vec3 u_GridMin;
uniform vec3 u_GridMax;

void main(){
    // computing face normals from world space edges
    vec3 e1 = v_WorldPos[1] - v_WorldPos[0];
    vec3 e2 = v_WorldPos[2] - v_WorldPos[0];
    vec3 faceNormal = abs(cross(e1, e2));

    // getting the axis along which the face "faces the most"
    // Taking 0 = X, 1 = Y, 2 = Z
    int dominantAxis = 2; // defaulting to Z axis
    if(faceNormal.x > faceNormal.y && faceNormal.x > faceNormal.z){
        dominantAxis = 0;
    }else if(faceNormal.y > faceNormal.x && faceNormal.y > faceNormal.z){
        dominantAxis = 1;
    }

    vec3 gridSize = u_GridMax - u_GridMin;
    // Projecting the vertices into the normalized device coordinates (Buzzwords after buzzwords...)
    // NDC basically being [-1, 1]. I don't know why I explained that tho.
    for(int i = 0; i < 3; i++){
        g_WorldPos = v_WorldPos[i];
        g_WorldNormal = v_WorldNormal[i];
        g_TexCoords   = v_TexCoords[i];

        // normalizing the world position vector to [0, 1] and remapping it to [-1, 1];
        vec3 ndc = ((v_WorldPos[i] - u_GridMin) / gridSize) * 2.0 - 1.0;

        if(dominantAxis == 0){
            // Looking down the x direction
            gl_Position = vec4(ndc.y, ndc.z, 0.0, 1.0);
        }else if(dominantAxis == 1){
            // Looking down the y direction
            gl_Position = vec4(ndc.x, ndc.z, 0.0, 1.0);
        }else{
            // Looking down the z direction
            gl_Position = vec4(ndc.x, ndc.y, 0.0, 1.0);
        }

        EmitVertex();
    }

    EndPrimitive();
}
