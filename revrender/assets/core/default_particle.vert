#version 460 core
// fixed attributes
layout (location = 0) in vec2 aQuadPos;
layout (location = 1) in vec2 aTexCoords;

// Attributes that change per instance
layout (location = 2) in vec3 aInstancePos;
layout (location = 3) in vec4 aInstanceColor;
layout (location = 4) in float aInstanceSize;
layout (location = 5) in float aInstanceAngle;

uniform mat4 uView;
uniform mat4 uProjection;

out vec2 TexCoords;
out vec4 Color;

void main(){
    float c = cos(aInstanceAngle);
    float s = sin(aInstanceAngle);

    vec2 rotatedPosition =vec2(
        aQuadPos.x * c - aQuadPos.y * s,
        aQuadPos.x * s + aQuadPos.y * c
    );

    vec3 cameraRight = vec3(uView[0][0], uView[1][0], uView[2][0]);
    vec3 cameraUp = vec3(uView[0][1], uView[1][1], uView[2][1]);

    vec3 worldPos = aInstancePos
                    + cameraRight * rotatedPosition.x * aInstanceSize
                    + cameraUp * rotatedPosition.y * aInstanceSize;
    TexCoords = aTexCoords;
    Color = aInstanceColor;

    gl_Position = uProjection * uView * vec4(worldPos, 1.0);
}
// void main() {
//     gl_Position = vec4(aQuadPos * 0.5, 0.0, 1.0);
// }
