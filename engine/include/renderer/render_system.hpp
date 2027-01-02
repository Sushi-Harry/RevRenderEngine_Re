#pragma once

#include "renderer/camera.hpp"
#include "renderer/dispatch_indirect_buffer.hpp"
#include "renderer/particle_system.hpp"
#include "renderer/reflection_probe.hpp"
#include "renderer/render_calls.hpp"
#include "core/resource_manager.hpp"
#include "renderer/renderables.hpp"
#include "renderer/renderer.hpp"
#include "renderer/skybox.hpp"
#include "renderer/ssbo.hpp"
#include "renderer/uniform_buffer.hpp"

struct CullStats{
    uint32_t _shadow_drawn = 0;
    uint32_t _shadow_culled = 0;
};

struct VXGISettings{
    int _resolution = 64;
    glm::vec3 _gridMin = glm::vec3(-10.0F);
    glm::vec3 _gridMax = glm::vec3(10.0F);
    uint32_t _texture3D = 0;
    uint32_t _staticTexture3D = 0;
    uint32_t _normalTexture3D = 0;
    uint32_t _staticNormalTexture3D = 0;
    uint32_t _radianceTexture3D = 0;
    uint32_t _occupiedCount = 0;
    bool _showVoxelDebug = false;
    float _GIIntensity = 1.0F;
    size_t _lastStaticHash = 0;
    // A flag for when the scene's static geometry moves
    bool _dirty = true;
    bool _hasDynamicObjects = false;
    std::shared_ptr<ShaderStorageBuffer> _voxel_ssbo;
    std::shared_ptr<ShaderStorageBuffer> _voxel_counter_ssbo;
    std::shared_ptr<DispatchIndirectBuffer> _dispatch_indirect_buffer;
};

class RenderSystem {
public:
    void Init();
    void Shutdown();

    void BeginFrame(const Camera3D& cam);

    void forwardLitPass(ResourceManager& res_mgr, const SceneData& scene_data, const glm::mat4& view, const glm::mat4& proj, const glm::vec3&);
    void geometryPass(ResourceManager& res_mgr);
    void lightingPass(ResourceManager& res_mgr, const SceneData& scene_data, bool use_pbr, const ReflectionProbe& probe);
    void particlePass(ResourceManager& res_mgr, const Camera3D& camera, const std::vector<ParticleSystem*>& systems);
    // Voxeliztion pass(es) / optionally plural cause I'm only adding it for static geometry right now
    void voxelizeStaticScene(ResourceManager& res_mgr, int _viewportx, int viewporty);
    void compactVoxels(ResourceManager& res_mgr);
    void voxelizeDynamicScene(ResourceManager& res_mgr, int _viewportx, int viewporty);
    void drawVoxelDebug(ResourceManager& res_mgr, const Camera3D& camera);
    // Light Injection
    void uploadLightsUBO(const SceneData& scene_data);
    void injectLight(ResourceManager& res_mgr, const SceneData& scene_data);
    void resizeVoxelGrid(int newRes);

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
    bool IsDirtyForVoxelization() const { return _voxelConfig._dirty; }
    void SetVoxelizationDirty();
    void SetVoxelizationNotDirty() { _voxelConfig._dirty = false; }
    bool CheckStaticSceneDirty();
    VXGISettings _voxelConfig;

    std::array<PointShadowCache, 4> _point_shadow_cache;
    std::array<SpotShadowCache, 4> _spot_shadow_cache;
private:
    CullStats _cull_stats;
    std::shared_ptr<VertexArray> _debug_voxel_vao;
    std::vector<RenderCall> _render_queue;
    std::shared_ptr<UniformBuffer> _camera_ubo;
    std::shared_ptr<UniformBuffer> _lights_ubo;
    std::unique_ptr<ParticleRenderer> _particle_renderer;
};
