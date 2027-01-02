#version 460 core

out vec4 FragColor;
in vec2 u_TexCoords;

layout (binding = 0) uniform sampler2D gAlbedoSpec;
layout (binding = 1) uniform sampler2D gNormal;
layout (binding = 2) uniform sampler2D gPosition;

const float PI = 3.14159265359;

const vec3 sampleOffsetDirections[8] = vec3[](
    vec3( 1,  1,  1), vec3( 1, -1,  1), vec3(-1, -1,  1), vec3(-1,  1,  1),
    vec3( 1,  1, -1), vec3( 1, -1, -1), vec3(-1, -1, -1), vec3(-1,  1, -1)
);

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
uniform sampler3D u_RadianceGrid;
uniform vec3 u_GridMin;
uniform vec3 u_GridMax;
uniform int u_VoxelResolution;
uniform float u_GIIntensity;

// For reflection probes
uniform samplerCube u_ReflectionProbe;
uniform vec3 u_ProbePos;
uniform vec3 u_ProbeBoxMin;
uniform vec3 u_ProbeBoxMax;
vec3 parallaxCorrect(vec3 R, vec3 worldPos) {
    vec3 firstPlane  = (u_ProbeBoxMax - worldPos) / R;
    vec3 secondPlane = (u_ProbeBoxMin - worldPos) / R;
    vec3 furthest    = max(firstPlane, secondPlane);
    float dist       = min(min(furthest.x, furthest.y), furthest.z);
    vec3 intersectPos = worldPos + R * dist;
    return normalize(intersectPos - u_ProbePos);
}

// const vec3 sampleOffsetDirections[20] = vec3[](
//     vec3( 1,  1,  1), vec3( 1, -1,  1), vec3(-1, -1,  1), vec3(-1,  1,  1),
//     vec3( 1,  1, -1), vec3( 1, -1, -1), vec3(-1, -1, -1), vec3(-1,  1, -1),
//     vec3( 1,  1,  0), vec3( 1, -1,  0), vec3(-1, -1,  0), vec3(-1,  1,  0),
//     vec3( 1,  0,  1), vec3(-1,  0,  1), vec3( 1,  0, -1), vec3(-1,  0, -1),
//     vec3( 0,  1,  1), vec3( 0, -1,  1), vec3( 0, -1, -1), vec3( 0,  1, -1)
// );

// HELPER FUNCTIONS FOR PBR
float DistributionGGX(vec3 N, vec3 H, float roughness){
    float a = roughness * roughness, a2 = a * a;
    float NdotH = max(dot(N, H), 0);
    float d = NdotH * NdotH * (a2 - 1.0) + 1.0;
    return a2 / (PI * d * d);
}
float GeometrySchlickGGX(float NdotX, float roughness){
    float k = (roughness + 1.0) * (roughness + 1.0) / 8.0;
    return NdotX / (NdotX * (1.0 - k) + k);
}
float GeometrySmith(vec3 N, vec3 V, vec3 L, float roughness){
    return GeometrySchlickGGX(max(dot(N, V), 0.0), roughness)
         * GeometrySchlickGGX(max(dot(N, L), 0.0), roughness);
}
vec3 fresnelSchlick(float cosTheta, vec3 F0){
    return F0 + (1.0 - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}
vec3 evalPBR(vec3 N, vec3 V, vec3 L, vec3 albedo, float roughness, float metalness, vec3 radiance){
    vec3 H = normalize(V + L);
    vec3 F0 = mix(vec3(0.04), albedo, metalness);

    float NDF = DistributionGGX(N, H, roughness);
    float G   = GeometrySmith(N, V, L, roughness);
    vec3  F   = fresnelSchlick(max(dot(H, V), 0.0), F0);

    vec3 numerator = NDF * G * F;
    float denominator = 4.0 * max(dot(N, V), 0.0) * max(dot(N, L), 0.0) + 0.0001;

    vec3 specular = numerator / denominator;

    vec3 kS = F;
    vec3 kD = (vec3(1.0) - kS) * (1.0 - metalness);

    float NdotL = max(dot(N, L), 0.0);
    return (kD * albedo / PI + specular) * radiance * NdotL;
}

vec3 worldToVoxelUVW(vec3 worldPos){
    return (worldPos - u_GridMin) / (u_GridMax - u_GridMin);
}

vec4 traceCone(vec3 origin, vec3 dir, float aperture, float maxDist){
    vec3 gridSize  = u_GridMax - u_GridMin;
    float maxAxis  = max(gridSize.x, max(gridSize.y, gridSize.z));
    float voxelSize = maxAxis / float(u_VoxelResolution);

    // color and alpha value accumulation
    vec3 accColor = vec3(0.0);
    float accAlpha = 0.0;
    // Start offset to avoid self occlusion against the current voxel
    float dist = voxelSize * 1.5;

    while(dist < maxDist && accAlpha < 0.99){
        float diameter = max(voxelSize, 2.0 * dist * aperture);
        float mipLevel = clamp(log2(diameter / voxelSize), 0.0, log2(float(u_VoxelResolution)));

        vec3 samplePos = origin + dir * dist;
        vec3 uvw = worldToVoxelUVW(samplePos);

        if (any(lessThan(uvw, vec3(0.0))) || any(greaterThan(uvw, vec3(1.0)))) {
            break;
        }

        vec4 sampled = textureLod(u_RadianceGrid, uvw, mipLevel);

        // Front-to-back alpha compositing
        float weight = (1.0 - accAlpha);
        accColor += weight * sampled.rgb;
        accAlpha += weight * sampled.a;

        dist += diameter * 0.5;
    }

    return vec4(accColor, accAlpha);
}

vec4 traceSpecularCone(vec3 worldPos, vec3 normal, vec3 viewDir, float roughness){
    vec3 worldSize = (u_GridMax - u_GridMin);
    float maxExtent = max(worldSize.x, max(worldSize.y, worldSize.z));
    float voxelSize = maxExtent / float(u_VoxelResolution);

    vec3 R = normalize(reflect(-viewDir, normal));

    float aperture = tan(clamp(roughness, 0.04, 1.0) * (PI / 4));

    float dist = voxelSize * 2.0;
    vec3 origin = worldPos + normal * (voxelSize * 1.5);

    vec4 acc = vec4(0.0);
    const float maxDist = maxExtent * 0.75;

    while(dist < maxDist && acc.a < 0.99){
        vec3 samplePos = origin + R * dist;
        vec3 uvw = (samplePos - u_GridMin) / worldSize;

        // if the cone leaves the voxel grid, just quit
        if(any(lessThan(uvw, vec3(0.0))) || any(greaterThan(uvw, vec3(1.0)))){
            break;
        }

        float diameter = max(voxelSize, 2.0 * aperture * dist);
        float mipLevel = clamp(log2(diameter/voxelSize), 0.0, 6.0);

        vec4 voxelSample = textureLod(u_RadianceGrid, uvw, mipLevel);
        float weight = (1.0 - acc.a);
        acc.rgb += weight * voxelSample.rgb;
        acc.a   += weight * voxelSample.a;

        dist += max(diameter * 0.5, voxelSize * 0.75);
    }
    return acc;
}

vec3 calcIndirectDiffuse(vec3 fragPos, vec3 N, vec3 albedo){
    // Build orthonormal basis around N
    // Man I studied this in college in a course called MFAIDS (Mathematical Foundation for AI and DS). Such a bullshit course istg
    vec3 up = abs(N.y) < 0.999 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0);
    vec3 tangent   = normalize(cross(up, N));
    vec3 bitangent = cross(N, tangent);

    // 5-cone hemisphere (1 straight up + 4 angled at 60°)
    const vec3 dirs[5] = vec3[](
        vec3( 0.0,   0.0,   1.0),
        vec3( 0.866, 0.0,   0.5),
        vec3(-0.866, 0.0,   0.5),
        vec3( 0.0,   0.866, 0.5),
        vec3( 0.0,  -0.866, 0.5)
    );
    const float weights[5] = float[](0.28, 0.18, 0.18, 0.18, 0.18);

    float maxDist = length(u_GridMax - u_GridMin) * 0.5;
    float aperture = 0.57735; // tan(30 deg) for ~60-degree cones

    vec3 gridSize = u_GridMax - u_GridMin;
    float voxelSize = max(gridSize.x, max(gridSize.y, gridSize.z)) / float(u_VoxelResolution);
    vec3 origin = fragPos + N * voxelSize * 1.5;

    vec3 indirect = vec3(0.0);
    for(int i = 0; i < 5; i++){
        vec3 worldDir = normalize(
            tangent * dirs[i].x
            + bitangent * dirs[i].y
            + N * dirs[i].z
        );
        indirect += weights[i] * traceCone(origin, worldDir, aperture, maxDist).rgb;
    }

    return indirect * albedo;
}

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

vec3 calc_spot_light(SpotLight light, vec3 N, vec3 fragPos, vec3 V, vec3 albedo, float roughness, float metalness, int layerIndex);
vec3 calc_directional_light(DirectionalLight light, vec3 N, vec3 fragPos, vec3 V, vec3 albedo, float roughness, float metalness);
vec3 calc_point_light(PointLight light, int lightIndex, vec3 N, vec3 fragPos, vec3 V, vec3 albedo, float roughness, float metalness);

vec3 calc_environment_reflection(samplerCube env_cmap, vec3 normal, vec3 fragpos, vec3 camerapos, float roughness) {
    vec3 I = normalize(fragpos - camerapos);
    vec3 R = reflect(I, normalize(normal));
    vec3 correctedR = parallaxCorrect(R, fragpos);
    float skyMip = roughness * 6.0;
    return textureLod(env_cmap, correctedR, skyMip).rgb;
}

void main() {

    vec4 normalRough = texture(gNormal, u_TexCoords);
    vec3 N = normalRough.rgb;

    // if normal is empty, we are looking at the sky background
    if (length(N) == 0.0) {
        discard;
    }
    N = normalize(N);
    float roughness = clamp(normalRough.a, 0.04, 1.0);

    vec3 fragPos = texture(gPosition, u_TexCoords).rgb;

    vec4 albedoMetal = texture(gAlbedoSpec, u_TexCoords);
    vec3 albedo = pow(albedoMetal.rgb, vec3(2.2));
    float metalness = albedoMetal.a;

    vec3 V = normalize(u_ViewPosition - fragPos);
    vec3 result = vec3(0.0);

    for (int i = 0; i < MAX_SPOT_LIGHTS; i++) {
        if (u_SpotLights[i]._enabled) {
            result += calc_spot_light(u_SpotLights[i], N, fragPos, V, albedo, roughness, metalness, i);
        }
    }

    for (int i = 0; i < MAX_POINT_LIGHTS; i++) {
        if (u_PointLights[i]._enabled != 0u) {
            result += calc_point_light(u_PointLights[i], i, N, fragPos, V, albedo, roughness, metalness);
        }
    }

    result += calc_directional_light(u_DirectionalLight, N, fragPos, V, albedo, roughness, metalness);
    vec3 F0 = mix(vec3(0.04), albedo, metalness);
    vec3 kS_indirect = F0 + (max(vec3(1.0 - roughness), F0) - F0) * pow(clamp(1.0 - max(dot(N, V), 0.0), 0.0, 1.0), 5.0);
    vec3 indirectDiffuse = calcIndirectDiffuse(fragPos, N, albedo);
    vec3 indirectSpecular = vec3(0.0);
    if (roughness < 0.85) {
        vec4 specTrace = traceSpecularCone(fragPos, N, V, roughness);
        vec3 probeColor = calc_environment_reflection(u_ReflectionProbe, N, fragPos, u_ViewPosition, roughness);

        // vec3 specularColor = mix(probeColor, specTrace.rgb, clamp(specTrace.a, 0.0, 1.0));
        vec3 specularColor = probeColor;
        float specFade = (1.0 - roughness) * (1.0 - roughness);
        indirectSpecular = specularColor * kS_indirect * specFade * u_GIIntensity;
    }
    vec3 finalColor = result + indirectDiffuse * u_GIIntensity + indirectSpecular;
    // vec3 finalColor = result + indirectDiffuse * u_GIIntensity;
    // vec3 finalColor = indirectDiffuse * 5.0;
    // Tone mapping + gamma correction
    // finalColor = finalColor / (finalColor + vec3(1.0));

    FragColor = vec4(finalColor, 1.0);
    // FragColor = vec4(textureLod(u_ReflectionProbe, normalize(fragPos - u_ProbePos), 0.0).rgb, 1.0);
}


vec3 calc_point_light(PointLight light, int lightIndex, vec3 N, vec3 fragPos, vec3 V, vec3 albedo, float roughness, float metalness) {
    if (light._enabled == 0u) {
        return vec3(0.0);
    }

    vec3 L = normalize(light._position - fragPos);
    float dist = length(light._position - fragPos);
    float NdotL = dot(N, L);
    if(NdotL <= 0.0) return vec3(0.0);
    float attenuation = 1.0 / (light._constant + light._linear * dist + light._quadratic * (dist * dist));
    if(attenuation < 0.005) return vec3(0.0);
    vec3 radiance = light._color * light._diffuse * attenuation;

    vec3 ambient = light._color * light._ambient * albedo * attenuation;
    float shadow = calc_shadows_point(fragPos, light._position, light._far_plane, lightIndex, u_ViewPosition, N);

    return ambient + (1.0 - shadow) * evalPBR(N, V, L, albedo, roughness, metalness, radiance);
}

vec3 calc_spot_light(SpotLight light, vec3 N, vec3 fragPos, vec3 V, vec3 albedo, float roughness, float metalness, int layerIndex) {
    if (!light._enabled) return vec3(0.0);

    vec3 L = normalize(light._position - fragPos);
    float theta = dot(L, normalize(-light._direction));
    float epsilon = light._inner_cutoff - light._outer_cutoff;
    float intensity = clamp((theta - light._outer_cutoff) / epsilon, 0.0, 1.0);

    float dist = length(light._position - fragPos);
    float attenuation = 1.0 / (light._constant + light._linear * dist + light._quadratic * dist * dist);
    vec3 radiance = light._color * light._diffuse * intensity * attenuation;

    vec3 ambient = light._color * light._ambient * albedo * attenuation;
    vec4 fragPosLightSpace = light._light_space_matrix * vec4(fragPos, 1.0);
    float shadow = calc_shadows_spot(L, fragPosLightSpace, N, layerIndex);

    return ambient + (1.0 - shadow) * evalPBR(N, V, L, albedo, roughness, metalness, radiance);
}

vec3 calc_directional_light(DirectionalLight light, vec3 N, vec3 fragPos, vec3 V, vec3 albedo, float roughness, float metalness) {
    if (!light._enabled) return vec3(0.0);

    vec3 L = normalize(-light._direction);
    vec3 radiance = light._color * light._diffuse;

    vec3 ambient = light._color * light._ambient * albedo;
    float shadow = calc_shadows_directional(L, light._light_space_matrix * vec4(fragPos, 1.0), N);

    return ambient + (1.0 - shadow) * evalPBR(N, V, L, albedo, roughness, metalness, radiance);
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

float calc_shadows_point(vec3 fragPos, vec3 lightPos, float farPlane, int lightIndex, vec3 viewPos, vec3 normal) {
    // return 0.0;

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
    int samples = 8;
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
