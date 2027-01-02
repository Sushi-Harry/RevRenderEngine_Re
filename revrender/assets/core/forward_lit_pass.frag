#version 460 core
out vec4 FragColor;

in vec3 v_WorldPos;
in vec3 v_WorldNormal;
in vec2 v_TexCoords;

layout(std140, binding=0) uniform CameraData {
    mat4 u_View;
    mat4 u_Projection;
    mat4 u_ViewProjection;
    vec3 u_ViewPosition;
};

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

layout(std140, binding=1) uniform LightData {
    DirectionalLight u_DirectionalLight;
    PointLight u_PointLights[MAX_POINT_LIGHTS];
    SpotLight u_SpotLights[MAX_SPOT_LIGHTS];
};

struct Material {
    sampler2D _texture_diffuse;
    sampler2D _texture_roughness;
    sampler2D _texture_metalness;
    vec3 _base_color;
    float _roughness;
    float _metalness;
    int _has_diffuse_map;
    int _has_roughness_map;
    int _has_metalness_map;
};

uniform Material u_Material;

vec3 getAlbedo() {
    if (u_Material._has_diffuse_map == 1) {
        return pow(texture(u_Material._texture_diffuse, v_TexCoords).rgb, vec3(2.2));
    }
    return pow(u_Material._base_color, vec3(2.2));
}

void main() {
    vec3 N = normalize(v_WorldNormal);
    vec3 V = normalize(u_ViewPosition - v_WorldPos);
    vec3 albedo = getAlbedo();

    // Small ambient floor so unlit faces aren't pure black inside the probe
    vec3 result = albedo * 0.08;

    // 1. Directional Light
    if (u_DirectionalLight._enabled) {
        vec3 L = normalize(-u_DirectionalLight._direction);
        float diff = max(dot(N, L), 0.0);
        vec3 H = normalize(L + V);
        float spec = pow(max(dot(N, H), 0.0), 32.0);

        result += u_DirectionalLight._ambient * albedo * u_DirectionalLight._color;
        result += diff * u_DirectionalLight._diffuse * albedo * u_DirectionalLight._color;
        result += spec * u_DirectionalLight._specular * 0.2 * u_DirectionalLight._color;
    }

    // 2. Point Lights
    for (int i = 0; i < 4; ++i) {
        if (u_PointLights[i]._enabled == 0) continue;
        vec3 toLight = u_PointLights[i]._position - v_WorldPos;
        float dist = length(toLight);
        vec3 L = toLight / max(dist, 0.0001);
        float atten = 1.0 / (u_PointLights[i]._constant + u_PointLights[i]._linear * dist + u_PointLights[i]._quadratic * dist * dist);

        float diff = max(dot(N, L), 0.0);
        vec3 H = normalize(L + V);
        float spec = pow(max(dot(N, H), 0.0), 32.0);

        vec3 contrib = u_PointLights[i]._ambient * albedo
                     + diff * u_PointLights[i]._diffuse * albedo
                     + spec * u_PointLights[i]._specular * 0.2;
        result += contrib * u_PointLights[i]._color * atten;
    }

    // 3. Spot Lights
    for (int i = 0; i < 4; ++i) {
        if (u_SpotLights[i]._enabled == false) continue;
        vec3 toLight = u_SpotLights[i]._position - v_WorldPos;
        float dist = length(toLight);
        vec3 L = toLight / max(dist, 0.0001);

        float theta = dot(L, normalize(-u_SpotLights[i]._direction));
        float epsilon = max(u_SpotLights[i]._inner_cutoff - u_SpotLights[i]._outer_cutoff, 0.0001);
        float intensity = clamp((theta - u_SpotLights[i]._outer_cutoff) / epsilon, 0.0, 1.0);
        float atten = 1.0 / (u_SpotLights[i]._constant + u_SpotLights[i]._linear * dist + u_SpotLights[i]._quadratic * dist * dist);

        float diff = max(dot(N, L), 0.0);
        vec3 H = normalize(L + V);
        float spec = pow(max(dot(N, H), 0.0), 32.0);

        vec3 contrib = (u_SpotLights[i]._ambient * albedo)
                     + (diff * u_SpotLights[i]._diffuse * albedo + spec * u_SpotLights[i]._specular * 0.2) * intensity;
        result += contrib * u_SpotLights[i]._color * atten;
    }

    FragColor = vec4(result, 1.0);
}
