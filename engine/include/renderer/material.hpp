#pragma once

#include <cstdint>
#include <utility>
#include <vector>
#include <memory>
#include "renderer/shader.hpp"

class ResourceManager;

class Material{
public:
    // Why are these assigned 0, 1, and 2? Look at the resource_manager.cpp's init function. Under the Default Values note
    // Default texture IDs from ResourceManager::init()
    uint32_t _diffuse_texture   = 0;
    uint32_t _roughness_texture = 1;
    uint32_t _metalness_texture = 1;
    uint32_t _normal_texture    = 2;
    glm::vec3 _base_color = glm::vec3(1.0F);

    // Fallback scalars (used when the corresponding map flag is false)
    float _roughness = 0.5F;
    float _metalness = 0.0F;
    bool _has_diffuse_map = false;
    bool _has_roughness_map = false;
    bool _has_metalness_map = false;

    uint32_t _id;
    Material() = default;

    // This is the meat and potatoes of this class. This is the reason I went through the trouble of modifying this from a basic struct to a separate class
    void Apply(ResourceManager& res_mgr, std::shared_ptr<Shader> _shader) const;
    std::shared_ptr<Shader> _shader;
};
