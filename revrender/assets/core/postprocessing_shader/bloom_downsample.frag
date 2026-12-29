#version 460 core

out vec4 FragColor;
in vec2 u_TexCoords;

layout(binding=0) uniform sampler2D u_SceneTexture;
uniform vec2 u_SrcTexelSize;
uniform int u_MipLevel;
uniform float u_Threshold;
uniform float u_SoftKnee;

vec3 preFilter(vec3 color){
    float brightness = max(color.r, max(color.g, color.b));
    float knee = u_Threshold * u_SoftKnee;
    float soft = brightness - u_Threshold + knee;
    soft = clamp(soft, 0.0, 2.0 * knee);
    soft = soft * soft / (4.0 * knee + 0.00001);
    float contribution = max(soft, brightness - u_Threshold) / max(brightness, 0.00001);

    return color * contribution;
}

float karisWeight(vec3 c){
    float luma = dot(c, vec3(0.2126, 0.7152, 0.0722));
    return 1.0 / (1.0 + luma);
}

void main(){
    float x = u_SrcTexelSize.x;
    float y = u_SrcTexelSize.y;

    vec3 a = texture(u_SceneTexture, u_TexCoords + vec2(-2*x,  2*y)).rgb;
    vec3 b = texture(u_SceneTexture, u_TexCoords + vec2(   0,  2*y)).rgb;
    vec3 c = texture(u_SceneTexture, u_TexCoords + vec2( 2*x,  2*y)).rgb;

    vec3 d = texture(u_SceneTexture, u_TexCoords + vec2(-2*x,    0)).rgb;
    vec3 e = texture(u_SceneTexture, u_TexCoords + vec2(   0,    0)).rgb;
    vec3 f = texture(u_SceneTexture, u_TexCoords + vec2( 2*x,    0)).rgb;

    vec3 g = texture(u_SceneTexture, u_TexCoords + vec2(-2*x, -2*y)).rgb;
    vec3 h = texture(u_SceneTexture, u_TexCoords + vec2(   0, -2*y)).rgb;
    vec3 i = texture(u_SceneTexture, u_TexCoords + vec2( 2*x, -2*y)).rgb;

    vec3 j = texture(u_SceneTexture, u_TexCoords + vec2(-x,  y)).rgb;
    vec3 k = texture(u_SceneTexture, u_TexCoords + vec2( x,  y)).rgb;
    vec3 l = texture(u_SceneTexture, u_TexCoords + vec2(-x, -y)).rgb;
    vec3 m = texture(u_SceneTexture, u_TexCoords + vec2( x, -y)).rgb;

    vec3 downsample;
    if(u_MipLevel == 0){
        vec3 g0 = (a + b + d + e) * 0.25;
        vec3 g1 = (b + c + e + f) * 0.25;
        vec3 g2 = (d + e + g + h) * 0.25;
        vec3 g3 = (e + f + h + i) * 0.25;
        vec3 g4 = (j + k + l + m) * 0.25;

        float w0 = karisWeight(g0);
        float w1 = karisWeight(g1);
        float w2 = karisWeight(g2);
        float w3 = karisWeight(g3);
        float w4 = karisWeight(g4);

        downsample = (g0 * w0 + g1 * w1 + g2 * w2 + g3 * w3 + g4 * w4) / (w0 + w1 + w2 + w3 + w4);
        downsample = preFilter(downsample);
    }else{
        downsample = e * 0.125;
        downsample += (a + c + g + i) * 0.03125;
        downsample += (b + d + f + h) * 0.0625;
        downsample += (j + k + l + m) * 0.125;
    }

    FragColor = vec4(max(downsample, vec3(0.0)), 1.0);
}
