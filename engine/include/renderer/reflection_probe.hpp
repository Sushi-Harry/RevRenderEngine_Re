#pragma once

#include "glm/glm.hpp"

class ResourceManager;
class RenderSystem;
class SceneData;
class Skybox;

struct ReflectionProbe{
    glm::vec3 _position = {0, 0, 0};
    glm::vec3 _boxMin{-15.0F, -6.0F, -15.0F};
    glm::vec3 _boxMax{ 15.0F,  10.0F,  15.0F};
    uint32_t _resolution = 256;

    uint32_t _fbo = 0;
    uint32_t _depth_rbo = 0;
    uint32_t _cubemap_id = 0;
    bool _dirty = 1;

    void Init();
    void Capture(ResourceManager& res_mgr, RenderSystem& render_system, SceneData& scene_data, Skybox* skybox);
};
