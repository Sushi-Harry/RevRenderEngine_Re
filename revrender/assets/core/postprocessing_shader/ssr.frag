#version 460

out vec4 FragColor;
in vec2 u_TexCoords;

layout (binding = 0) uniform sampler2D u_SceneTexture;
layout (binding = 1) uniform sampler2D gAlbedoSpec;
layout (binding = 2) uniform sampler2D gNormal;
layout (binding = 3) uniform sampler2D gPosition;

uniform mat4 u_View;
uniform mat4 u_Projection;

uniform int u_MaxSteps;
uniform int u_BinarySteps;

uniform float u_StepSize;
uniform float u_Thickness;
uniform float u_MaxRoughness;
uniform float u_Strength;

vec3 fresnelSchlick(float cosTheta, vec3 F0){
    return F0 + (1.0 - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}
vec2 projectToUV(vec3 viewPos){
    vec4 clip = u_Projection * vec4(viewPos, 1.0);

    clip.xyz /= clip.w;
    return clip.xy * 0.5 + 0.5;
}

bool inScreen(vec2 uv){
    return uv.x >= 0.0 && uv.x <=1.0 && uv.y >= 0.0 && uv.y <=1.0;
}

float edgeFade(vec2 uv){
    vec2 fade = smoothstep(0.0, 1.0, uv) * (1.0 - smoothstep(0.9, 1.0, uv));
    return fade.x * fade.y;
}

void main(){
    vec3 sceneColor = texture(u_SceneTexture, u_TexCoords).rgb;

    vec4 normalRough = texture(gNormal, u_TexCoords);
    vec3 worldNormal = normalRough.rgb;

    if(length(worldNormal) < 0.001){
        // either the skybox or the emptuy pixel
        FragColor = vec4(sceneColor, 1.0);
        return;
    }

    float roughness = clamp(normalRough.a, 0.04, 1.0);
    if(roughness > u_MaxRoughness){
        FragColor = vec4(sceneColor, 1.0);
        return;
    }

    vec4 albedoMetal = texture(gAlbedoSpec, u_TexCoords);
    vec3 albedo = pow(albedoMetal.rgb, vec3(2.2));
    float metalness = albedoMetal.a;

    vec3 worldPos = texture(gPosition, u_TexCoords).rgb;

    vec3 viewPos = (u_View * vec4(worldPos, 1.0)).xyz;
    vec3 viewNormal = normalize(mat3(u_View) * normalize(worldNormal));
    vec3 viewDir = normalize(viewPos);
    vec3 reflectDir = normalize(reflect(viewDir, viewNormal));

    if (dot(reflectDir, viewNormal) <= 0.0) {
        FragColor = vec4(sceneColor, 1.0);
        return;
    }

    // Now we start ray marching process
    vec3 rayPos = viewPos + viewNormal * 0.15;
    vec3 stepVec = reflectDir * u_StepSize;

    bool hit = false;
    vec2 hitUV = vec2(0.0);

    for(int i = 0; i < u_MaxSteps; i++){
        rayPos += stepVec;
        vec2 uv = projectToUV(rayPos);
        if(!inScreen(uv)) break;

        vec3 sampleWorldPos = texture(gPosition, uv).rgb;
        float sampleViewZ = (u_View * vec4(sampleWorldPos, 1.0)).z;
        float depthDiff = sampleViewZ - rayPos.z;
        vec3 sampleNormal = texture(gNormal, uv).rgb;
        if(length(sampleNormal) < 0.001) continue;

        if(depthDiff >= 0.0 && depthDiff < u_Thickness){
            vec3 lo = rayPos - stepVec;
            vec3 hi = rayPos;
            for(int b = 0; b < u_BinarySteps; b++){
                vec3 mid = 0.5 * (lo + hi);
                vec2 midUV = projectToUV(mid);
                if(!inScreen(midUV)) break;

                vec3 midWorld = texture(gPosition, midUV).rgb;
                float midZ = (u_View * vec4(midWorld, 1.0)).z;
                if(midZ - mid.z >= 0.0){
                    hi = mid; hitUV = midUV;
                }else{
                    lo = mid;
                }
            }
            hit = inScreen(hitUV);
            break;
        }
    }

    if(!hit){
        FragColor = vec4(sceneColor, 1.0);
        return;
    }

    vec3 reflectColor = texture(u_SceneTexture, hitUV).rgb;

    float NdotV = max(dot(viewNormal, -viewDir), 0.0);
    vec3 F0 = mix(vec3(0.04), albedo, metalness);
    vec3 fresnel = fresnelSchlick(NdotV, F0);

    float roughFade = 1.0 - smoothstep(0.0, u_MaxRoughness, roughness);
    float fade = edgeFade(hitUV) * roughFade * u_Strength;

    vec3 outColor = mix(sceneColor, reflectColor, clamp(fresnel * fade, 0.0, 1.0));
    FragColor = vec4(outColor, 1.0);
    // FragColor = vec4(hit ? vec3(hitUV, 0.0) : vec3(0.0), 1.0);
}
