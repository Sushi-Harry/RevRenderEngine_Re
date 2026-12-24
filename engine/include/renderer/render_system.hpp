#pragma once

#include "renderer/camera.hpp"
#include "renderer/particle_system.hpp"
#include "renderer/render_calls.hpp"
#include "core/resource_manager.hpp"
#include "renderer/renderables.hpp"
#include "renderer/renderer.hpp"
#include "renderer/skybox.hpp"
#include "renderer/uniform_buffer.hpp"

struct CullStats{
    uint32_t _shadow_drawn = 0;
    uint32_t _shadow_culled = 0;
};

class RenderSystem {
public:
    void Init();
    void Shutdown();

    void BeginFrame(const Camera3D& cam);

    void geometryPass(ResourceManager& res_mgr);
    void lightingPass(ResourceManager& res_mgr, const SceneData& scene_data, bool use_pbr);
    void particlePass(ResourceManager& res_mgr, const Camera3D& camera, const std::vector<ParticleSystem*>& systems);

    void Submit(const RenderCall& _render_packet, ResourceManager& res_mgr);
    void ShadowMappingRenderPass(ResourceManager& res_mgr, const glm::mat4& light_space_matrix);
    void PointLightShadowMappingRenderPass(ResourceManager& res_mgr, const glm::mat4& light_space_matrix, const glm::vec3& light_pos, float far_plane);
    glm::mat4 CalculateLightSpaceMatrix(const DirectionalLightComponent& dirLight, const Camera3D& cam);
    glm::mat4 CalculateLightSpaceMatrix(const SpotLightComponent& sptLight, const Camera3D& cam);
    std::array<glm::mat4, 6> CalculatePointLightSpaceMatrices(const PointLightComponent& light, float far_plane);
    void ClearRenderQueue();
    void EndFrame(ResourceManager& res_mgr, const SceneData& scene_data);

    bool AnyCasterInSphere(const glm::vec3& center, float radius) const;
    const CullStats& GetCullStats() const { return _cull_stats;}

private:
    CullStats _cull_stats;
    std::vector<RenderCall> _render_queue;
    std::shared_ptr<UniformBuffer> _camera_ubo;
    std::shared_ptr<UniformBuffer> _lights_ubo;
    std::unique_ptr<ParticleRenderer> _particle_renderer;
};
