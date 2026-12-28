#version 460 core

in vec2 TexCoords;
in vec4 Color;

uniform sampler2D uParticleTex;
uniform bool uUseTexture;

out vec4 FragColor;

void main(){
    vec4 tex = uUseTexture ? texture(uParticleTex, TexCoords) : vec4(1.0);
    vec4 finalColor = tex * Color;

    if(finalColor.a < 0.01){
        discard;
    }

    FragColor = finalColor;
}

// void main(){

//     FragColor = vec4(1.0, 0.0, 1.0, 1.0);;
// }
