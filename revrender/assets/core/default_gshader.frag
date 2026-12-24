#version 460

// RGBA8F, rgb = albedo, a = metalness
layout (location = 0) out vec4 gAlbedoMetal;
// RGBA16F, rgb = world normal, a = roughness
layout (location = 1) out vec4 gNormalRough;
// RGBA16F, rgb = world pos, a = isDynamic (0.0 or 1.0)
layout (location = 2) out vec4 gPositionStatic;
// INT32, entityID
layout (location = 3) out int gEntityID;

in vec3 FragWorldPos;
in vec3 FragNormal;
in vec2 FragTexCoords;

struct Material{
    sampler2D _texture_diffuse;
    sampler2D _texture_roughness;
    sampler2D _texture_metalness;
    vec3 _base_color;
    float _metalness;
    float _roughness;
    int _has_diffuse_map;
    int _has_roughness_map;
    int _has_metalness_map;
};

uniform Material u_Material;
uniform int u_EntityID;
uniform float u_IsDynamic; // 0.0 = static, 1.0 = dynamic

void main(){
    vec4 diffuseTexColor = texture(u_Material._texture_diffuse, FragTexCoords);
    if (diffuseTexColor.a < 0.1) discard;

    vec3 albedo = u_Material._has_diffuse_map != 0
       ? texture(u_Material._texture_diffuse, FragTexCoords).rgb
       : u_Material._base_color;

    float roughness = (u_Material._has_roughness_map != 0)
        ? texture(u_Material._texture_roughness, FragTexCoords).r
        : u_Material._roughness;

    float metalness = (u_Material._has_metalness_map != 0)
        ? texture(u_Material._texture_metalness, FragTexCoords).r
        : u_Material._metalness;

    gAlbedoMetal = vec4(albedo, metalness);
    gNormalRough = vec4(normalize(FragNormal), clamp(roughness, 0.04, 1.0));
    gPositionStatic = vec4(FragWorldPos, u_IsDynamic);
    gEntityID = u_EntityID;
}
