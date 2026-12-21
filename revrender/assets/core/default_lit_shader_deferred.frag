#version 460 core

out vec4 FragColor;
in vec2 u_TexCoords;

layout (binding = 0) uniform sampler2D gAlbedoSpec;
layout (binding = 1) uniform sampler2D gNormal;
layout (binding = 2) uniform sampler2D gPosition;

// 48+64 Bytes after 8 bytes of padding
struct DirectionalLight{
    // 16 Bytes
    vec3 _direction;
    bool _enabled;

    // 16 Bytes
    vec3 _color;
    float _ambient;

    // 64 Bytes
    mat4 _light_space_matrix;

    // 8 Bytes
    float _specular;
    float _diffuse;
    // Another 8 bytes padded
};

// 64 Bytes (after 4 bytes of padding)
// This gave me a LOT of problem.
struct PointLight {
    vec3  _position;   // offset 0
    uint  _enabled;    // offset 12

    vec3  _color;      // offset 16
    float _ambient;    // offset 28

    float _constant;   // offset 32
    float _linear;     // offset 36
    float _quadratic;  // offset 40
    float _specular;   // offset 44

    float _diffuse;    // offset 48
    float _far_plane;  // offset 52

    float _pad0;       // offset 56
    float _pad1;       // offset 60
};

// 144 Bytes (after 8 bytes of padding)
struct SpotLight{
    // 16 Bytes
    vec3 _position;
    bool _enabled;

    // 16 Bytes
    vec3 _direction;
    float _constant;

    // 16 Bytes
    vec3 _color;
    float _linear;

    // 64 Bytes
    mat4 _light_space_matrix;

    // 16 Bytes
    float _quadratic;
    float _ambient;
    float _specular;
    float _diffuse;

    // 8 Bytes.
    float _inner_cutoff;
    float _outer_cutoff;

    // Another padded 8 Bytes.
};

#define MAX_SPOT_LIGHTS 4
#define MAX_POINT_LIGHTS 4

layout(std140, binding=0) uniform CameraData {
    mat4 u_View;
    mat4 u_Projection;
    mat4 u_ViewProjection;
    vec3 u_ViewPosition;
};

layout(std140, binding=1) uniform LightData {
    DirectionalLight u_DirectionalLight;
    PointLight u_PointLights[MAX_POINT_LIGHTS];
    SpotLight u_SpotLights[MAX_SPOT_LIGHTS];
};

uniform samplerCube u_Skybox;

uniform sampler2DArray u_ShadowMaps_SpotLight;
uniform samplerCubeArray u_ShadowMaps_PointLight;
uniform sampler2D u_ShadowMap;

const vec3 sampleOffsetDirections[20] = vec3[](
    vec3( 1,  1,  1), vec3( 1, -1,  1), vec3(-1, -1,  1), vec3(-1,  1,  1),
    vec3( 1,  1, -1), vec3( 1, -1, -1), vec3(-1, -1, -1), vec3(-1,  1, -1),
    vec3( 1,  1,  0), vec3( 1, -1,  0), vec3(-1, -1,  0), vec3(-1,  1,  0),
    vec3( 1,  0,  1), vec3(-1,  0,  1), vec3( 1,  0, -1), vec3(-1,  0, -1),
    vec3( 0,  1,  1), vec3( 0, -1,  1), vec3( 0, -1, -1), vec3( 0,  1, -1)
);

float computeCubeDepth(vec3 fragToLight, float nearPlane, float farPlane){
    vec3 absVec = abs(fragToLight);
    float localZ = max(absVec.x, max(absVec.y, absVec.z));
    float a = farPlane / (farPlane - nearPlane);
    float b = (farPlane * nearPlane) / (farPlane - nearPlane);
    return a - (b / localZ);
}

float calc_shadows_directional(vec3 lightDir, vec4 fragPosLightSpace, vec3 normal);
float calc_shadows_spot(vec3 lightDir, vec4 fragPosLightSpace, vec3 normal, int layerIndex);
float calc_shadows_point(vec3 fragPos, vec3 lightPos, float farPlane, int lightIndex, vec3 viewPos, vec3 normal);

vec3 calc_spot_light(SpotLight light, vec3 normal, vec3 fragPos, vec3 viewDir, vec3 texDiffuse, vec3 texSpecular, float shininess, int layerIndex);
vec3 calc_directional_light(DirectionalLight light, vec3 normal, vec3 fragPos, vec3 viewDir, vec3 texDiffuse, vec3 texSpecular, float shininess);
vec3 calc_point_light(PointLight light, int lightIndex, vec3 normal, vec3 fragPos, vec3 viewPos, vec3 albedo, float specStrength);

vec3 calc_environment_reflection(samplerCube env_cmap, vec3 normal, vec3 fragpos, vec3 camerapos){
    vec3 I = normalize(fragpos - camerapos);
    vec3 R = reflect(I, normalize(normal));
    vec3 reflectColor = texture(env_cmap, R).rgb;
    return reflectColor;
}

void main() {

    vec3 fragPos = texture(gPosition, u_TexCoords).rgb;
    vec4 normalSample = texture(gNormal, u_TexCoords);
    vec3 norm = normalSample.rgb;

    // if normal is empty, we are looking at the sky background
    if (length(norm) == 0.0) {
        discard;
    }
    vec4 albedoSample = texture(gAlbedoSpec, u_TexCoords);
    vec3 diffColor = albedoSample.rgb;         // Extracted diffuse color!
    vec3 specColor = vec3(albedoSample.a);     // Extracted specular intensity!

    float shininess = 32.0;

    vec3 viewDir = normalize(u_ViewPosition - fragPos);
    vec3 result = vec3(0.0);

    float material_reflectivity = pow(1.0 - max(dot(norm, viewDir), 0.0), 5.0);

    for(int i = 0; i < MAX_SPOT_LIGHTS; i++) {
        if(u_SpotLights[i]._enabled) {
            result += calc_spot_light(u_SpotLights[i], norm, fragPos, viewDir, diffColor, specColor, shininess, i);
        }
    }

    for(int i = 0; i < MAX_POINT_LIGHTS; i++) {
        if(u_PointLights[i]._enabled != 0u) {
            result += calc_point_light(u_PointLights[i], i, norm, fragPos, u_ViewPosition, diffColor, albedoSample.a);
        }
    }

    result += calc_directional_light(u_DirectionalLight, norm, fragPos, viewDir, diffColor, specColor, shininess);
    vec3 reflectionColor = calc_environment_reflection(u_Skybox, norm, fragPos, u_ViewPosition);
    vec3 finalColor = mix(result, reflectionColor, material_reflectivity);

    FragColor = vec4(finalColor, 1.0);
    // FragColor = vec4(texture(gAlbedoSpec, u_TexCoords).rgb, 1.0);
}


vec3 calc_point_light(PointLight light, int lightIndex, vec3 normal, vec3 fragPos, vec3 viewPos, vec3 albedo, float specStrength) {
    if (light._enabled == 0u) {
        return vec3(0.0);
    }

    vec3 lightDir = normalize(light._position - fragPos);
    vec3 viewDir  = normalize(viewPos - fragPos);

    // Diffuse
    float diff = max(dot(normal, lightDir), 0.0);

    // Specular
    vec3 halfwayDir = normalize(lightDir + viewDir);
    float spec = pow(max(dot(normal, halfwayDir), 0.0), 32.0);

    // Attenuation
    float dist = length(light._position - fragPos);
    float attenuation = 1.0 / (light._constant + light._linear * dist + light._quadratic * (dist * dist));

    vec3 ambient  = light._color * light._ambient  * albedo * attenuation;
    vec3 diffuse  = light._color * light._diffuse  * diff   * albedo * attenuation;
    vec3 specular = light._color * light._specular * spec   * specStrength * attenuation;

    float shadow = calc_shadows_point(fragPos, light._position, light._far_plane, lightIndex, viewPos, normal);
    return ambient + (1.0 - shadow) * (diffuse + specular);
}

vec3 calc_spot_light(SpotLight light, vec3 normal, vec3 fragPos, vec3 viewDir, vec3 texDiffuse, vec3 texSpecular, float shininess, int layerIndex) {
    if(!light._enabled) return vec3(0.0);

    vec3 lightDir = normalize(light._position - fragPos);
    float theta = dot(lightDir, normalize(-light._direction));

    float epsilon = light._inner_cutoff - light._outer_cutoff;
    float intensity = clamp((theta - light._outer_cutoff) / epsilon, 0.0, 1.0);

    float dist = length(light._position - fragPos);
    float attenuation = 1.0 / (light._constant + (light._linear * dist) + (light._quadratic * dist * dist));
    vec3 reflectDir = reflect(-lightDir, normal);

    vec3 ambient = light._color * light._ambient * texDiffuse;

    float diff = max(dot(normal, lightDir), 0.0);
    vec3 diffuse = light._color * light._diffuse * diff * texDiffuse;

    float spec = pow(max(dot(viewDir, reflectDir), 0.0), shininess);
    vec3 specular = light._color * spec * light._specular * texSpecular;

    vec4 fragPosLightSpace = light._light_space_matrix * vec4(fragPos, 1.0);
    float shadow = calc_shadows_spot(lightDir, fragPosLightSpace, normal, layerIndex);

    return (ambient + ((1.0 - shadow) * (diffuse + specular) * intensity)) * attenuation;
}

vec3 calc_directional_light(DirectionalLight light, vec3 normal, vec3 fragPos, vec3 viewDir, vec3 texDiffuse, vec3 texSpecular, float shininess) {
    if(!light._enabled) return vec3(0.0);

    vec3 lightDir = normalize(-light._direction);
    vec3 reflectDir = reflect(-lightDir, normal);

    vec3 ambient = light._color * light._ambient * texDiffuse;

    float diff = max(dot(normal, lightDir), 0.0);
    vec3 diffuse = light._color * light._diffuse * diff * texDiffuse;

    float spec = pow(max(dot(viewDir, reflectDir), 0.0), shininess);
    vec3 specular = light._color * light._specular * spec * texSpecular;

    float shadow = calc_shadows_directional(normalize(-light._direction), (light._light_space_matrix * vec4(fragPos, 1.0)), normal);

    return ambient + (1.0 - shadow) * (diffuse + specular);
}

float calc_shadows_directional(vec3 lightDir, vec4 fragPosLightSpace, vec3 normal) {
    vec3 projCoords = fragPosLightSpace.xyz / fragPosLightSpace.w;
    projCoords = projCoords * 0.5 + 0.5;
    if(projCoords.z > 1.0) return 0.0;

    float currentDepth = projCoords.z;
    float bias = max(0.05 * (1.0 - dot(normal, lightDir)), 0.005);
    float shadow = 0.0;
    vec2 texelSize = 1.0 / textureSize(u_ShadowMap, 0);

    for(int x = -1; x <= 1; ++x) {
        for(int y = -1; y <= 1; ++y) {
            float pcfDepth = texture(u_ShadowMap, projCoords.xy + vec2(x, y) * texelSize).r;
            shadow += currentDepth - bias > pcfDepth  ? 1.0 : 0.0;
        }
    }
    shadow /= 9.0;

    return shadow;
}

float calc_shadows_spot(vec3 lightDir, vec4 fragPosLightSpace, vec3 normal, int layerIndex) {
    vec3 projCoords = fragPosLightSpace.xyz / fragPosLightSpace.w;
    projCoords = projCoords * 0.5 + 0.5;
    if(projCoords.z > 1.0) return 0.0;

    float currentDepth = projCoords.z;
    float bias = max(0.05 * (1.0 - dot(normal, lightDir)), 0.001);
    float shadow = 0.0;

    vec2 texelSize = 1.0 / vec2(textureSize(u_ShadowMaps_SpotLight, 0).xy);

    for(int x = -1; x <= 1; ++x) {
        for(int y = -1; y <= 1; ++y) {
            vec3 uvLayer = vec3(projCoords.xy + vec2(x, y) * texelSize, float(layerIndex));
            float pcfDepth = texture(u_ShadowMaps_SpotLight, uvLayer).r;
            shadow += (currentDepth - bias > pcfDepth) ? 1.0 : 0.0;
        }
    }
    shadow /= 9.0;

    return shadow;
}

// float calc_shadows_point(vec3 fragPos, vec3 lightPos, float farPlane, int lightIndex, vec3 viewPos){
//     vec3 fragToLight = fragPos - lightPos;
//     float currentDepth = length(fragToLight);

//     // If the fragment is outside the shadow cubemap's far plane, don't shadow it
//     if (currentDepth >= farPlane) {
//         return 0.0;
//     }

//     float shadow = 0.0;
//     float bias = 0.05;
//     int samples = 20;
//     float viewDistance = length(viewPos - fragPos);
//     // Slightly widen the PCF radius with distance so close shadows stay crisp
//     float diskRadius = (1.0 + (viewDistance / farPlane)) / 25.0;

//     for (int i = 0; i < samples; ++i) {
//         float closestDepth = texture(
//             u_ShadowMaps_PointLight,
//             vec4(fragToLight + sampleOffsetDirections[i] * diskRadius, float(lightIndex))
//         ).r;
//         closestDepth *= farPlane; // Undo the [0, 1] normalization

//         if (currentDepth - bias > closestDepth) {
//             shadow += 1.0;
//         }
//     }

//     return shadow / float(samples);
// }

float calc_shadows_point(vec3 fragPos, vec3 lightPos, float farPlane, int lightIndex, vec3 viewPos, vec3 normal) {
    vec3 fragToLight = fragPos - lightPos;
    float nearPlane = 0.5;

    vec3 absVec = abs(fragToLight);
    float localZ = max(absVec.x, max(absVec.y, absVec.z));
    if (localZ <= nearPlane || localZ >= farPlane) {
        return 0.0;
    }

    // Negative when surface faces the light (normal is perpendicular to plane)
    float planeDist = dot(normal, fragToLight);
    if (planeDist >= 0.0) {
        return 0.0;
    }

    float currentDepth = computeCubeDepth(fragToLight, nearPlane, farPlane);
    float nDotL = clamp(-planeDist / length(fragToLight), 0.0, 1.0);
    float bias = max(0.001 * (1.0 - nDotL), 0.0003);

    // Center sample
    float centerDepth = texture(u_ShadowMaps_PointLight, vec4(fragToLight, float(lightIndex))).r;
    float shadow = (currentDepth - bias > centerDepth) ? 1.0 : 0.0;

    float diskRadius = length(fragToLight) * 0.01;
    int samples = 20;
    for (int i = 0; i < samples; ++i) {
        vec3 sampleDir = fragToLight + sampleOffsetDirections[i] * diskRadius;
        float denom = dot(normal, sampleDir);

        float sampleDepth = currentDepth;
        if (denom < -0.001) {
            float t = clamp(planeDist / denom, 0.5, 1.5);
            vec3 hitPos = sampleDir * t;
            vec3 absHit = abs(hitPos);
            float hitZ = max(absHit.x, max(absHit.y, absHit.z));
            if (hitZ <= nearPlane || hitZ >= farPlane) {
                continue;
            }
            sampleDepth = computeCubeDepth(hitPos, nearPlane, farPlane);
        }

        float closestDepth = texture(
            u_ShadowMaps_PointLight,
            vec4(sampleDir, float(lightIndex))
        ).r;

        if (sampleDepth - bias > closestDepth) {
            shadow += 1.0;
        }
    }

    return shadow / float(samples + 1);
}
