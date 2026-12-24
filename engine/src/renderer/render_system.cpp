#include "core/application.hpp"
#include "core/utilities.hpp"
#include "ecs/render_buffer_data.hpp"
#include "renderer/renderer.hpp"
#include "renderer/render_system.hpp"
#include "renderer/render_calls.hpp"
#include "renderer/material.hpp"
#include "renderer/culling.hpp"

void RenderSystem::Init(){
    _camera_ubo = UniformBuffer::Create(sizeof(CameraBufferData), 0);
    _lights_ubo = UniformBuffer::Create(sizeof(LightBufferData), 1);
    _particle_renderer = ParticleRenderer::Create(1000);
}

void RenderSystem::BeginFrame(const Camera3D& cam){
    _render_queue.clear();

    CameraBufferData cameraData;
    cameraData.Projection = cam.getProjectionMatrix();
    cameraData.ViewProjection = cam.getViewProjMatrix();
    cameraData.View = cam.getViewMatrix();
    cameraData.ViewPosition = cam.getViewPos();
    _camera_ubo->setData(&cameraData, sizeof(CameraBufferData));
}

void RenderSystem::Submit(const RenderCall& _render_packet, ResourceManager& res_mgr){
    _render_queue.push_back(_render_packet);
}

void RenderSystem::EndFrame(ResourceManager& res_mgr, const SceneData& scene_data){
    std::sort(_render_queue.begin(), _render_queue.end(), [](const RenderCall& a, const RenderCall& b){
        // So first we're gonna be sorting according to the shader
        if(a._shader_id != b._shader_id){
            return a._shader_id < b._shader_id;
        }
        // Next we're gonna sort by materials if the shaders are same
        if(a._material_id != b._material_id){
            return a._material_id < b._material_id;
        }
        // Now if both shader and material are same, we'll sort by the vao
        return a._vao < b._vao;
    });
    // Everything's been sorted now. We can now move on to setting uniforms.

    // This is for the directional light.
    LightBufferData lightData{};
    lightData._directional_light._direction = scene_data._directional_light._direction;
    lightData._directional_light._enabled = scene_data._directional_light._enabled ? 1 : 0; // lol
    lightData._directional_light._color = scene_data._directional_light._color;
    lightData._directional_light._ambient = scene_data._directional_light._ambient;
    lightData._directional_light._diffuse = scene_data._directional_light._diffuse;
    lightData._directional_light._specular = scene_data._directional_light._specular;
    lightData._directional_light._light_space_matrix = CalculateLightSpaceMatrix(scene_data._directional_light, scene_data._camera);

    // Now moving to the spot lights
    for(int i = 0; i < 4; i++){
        if(i < scene_data._spot_lights.size()) {
            lightData._spot_lights[i]._position     = scene_data._spot_lights[i]._position;
            lightData._spot_lights[i]._enabled      = scene_data._spot_lights[i]._enabled ? 1 : 0;
            lightData._spot_lights[i]._direction    = scene_data._spot_lights[i]._direction;
            lightData._spot_lights[i]._color        = scene_data._spot_lights[i]._color;
            lightData._spot_lights[i]._constant     = scene_data._spot_lights[i]._constant;
            lightData._spot_lights[i]._linear       = scene_data._spot_lights[i]._linear;
            lightData._spot_lights[i]._quadratic    = scene_data._spot_lights[i]._quadratic;
            lightData._spot_lights[i]._ambient      = scene_data._spot_lights[i]._ambient;
            lightData._spot_lights[i]._diffuse      = scene_data._spot_lights[i]._diffuse;
            lightData._spot_lights[i]._specular     = scene_data._spot_lights[i]._specular;

            // Pre-calculate cosines on the CPU so your fragment shader stays blazing fast!
            lightData._spot_lights[i]._inner_cutoff = glm::cos(glm::radians(scene_data._spot_lights[i]._inner_cutoff));
            lightData._spot_lights[i]._outer_cutoff = glm::cos(glm::radians(scene_data._spot_lights[i]._outer_cutoff));

            // Leave space matrix placeholder for spotlight shadow maps later
            lightData._spot_lights[i]._light_space_matrix = scene_data._spot_lights[i]._light_space_matrix;
        } else {
            lightData._spot_lights[i]._enabled = 0U;
        }
    }
    _lights_ubo->setData(&lightData, sizeof(LightBufferData));

    // Executing the drawing stuff
    uint32_t current_shader_id = std::numeric_limits<uint32_t>::max();
    uint32_t current_material_id = std::numeric_limits<uint32_t>::max();
    for(const auto& call : _render_queue){
        if(call._shader_id != current_shader_id){
            std::shared_ptr<Shader> activeShader = res_mgr.get_shader(call._shader_id);
            activeShader->bindShader();
            if(scene_data._directional_shadow_map_id){
                GeneralRenderCalls::bindTexture(scene_data._directional_shadow_map_id, TextureSlots::REV_SHADOWMAP_DIRECTIONAL);
                activeShader->setInt("u_ShadowMap", TextureSlots::REV_SHADOWMAP_DIRECTIONAL);

                // || ||    ========       ||===||
                // ||=||       ||          ||===<
                // || || ELD   || OGETHER  ||===|| Y

                // || ||         /\        ..__,
                // ||=||        /__\       ||__|
                // || || OPES  //  \\ ND   ||  RAYERS
            }
            if(scene_data._spot_shadow_map_id){
                GeneralRenderCalls::bindTexture(scene_data._spot_shadow_map_id, TextureSlots::REV_SHADOWMAP_SPOTLIGHT);
                activeShader->setInt("u_ShadowMaps_SpotLight", TextureSlots::REV_SHADOWMAP_SPOTLIGHT);
            }
            activeShader->setInt("u_Skybox", TextureSlots::REV_ENVIRONMENT_SKYBOX);
            current_shader_id = call._shader_id;
            current_material_id = std::numeric_limits<uint32_t>::max();
        }
        std::shared_ptr<Shader> activeShader = res_mgr.get_shader(call._shader_id);

        // Now setting the material data in the shader if material data exists
        if(call._material_id != current_material_id){
            const Material& mat = res_mgr.get_material(call._material_id);
            mat.Apply(res_mgr, activeShader);
            current_material_id = call._material_id;
        }
        // Uploading the model matrix and other stuff
        activeShader->setMat4("u_ModelMatrix", call._model_matrix);
        activeShader->setInt("u_EntityID", static_cast<uint32_t>(call._entity_id));
        DrawCommands::DrawIndexed(call._vao, call._idx_count);
    }
}

void RenderSystem::ShadowMappingRenderPass(ResourceManager& res_mgr, const glm::mat4& light_space_mat){
    auto shadow_map_shader =res_mgr.get_shader("shadow_map_shader");
    shadow_map_shader->bindShader();
    shadow_map_shader->setMat4("u_LightSpaceMatrix", light_space_mat);

    const Frustum light_frustum = Frustum::FromMatrix(light_space_mat);

    std::shared_ptr<VertexArray> current_vao = nullptr;
    for(const auto& call : _render_queue){
        if(!light_frustum.IntersectsAABB(call._world_aabb)){
            _cull_stats._shadow_culled++;
            continue;
        }

        if(call._vao != current_vao){
            call._vao->bind();
            current_vao = call._vao;
        }
        shadow_map_shader->setMat4("u_ModelMatrix", call._model_matrix);

        DrawCommands::DrawIndexed(call._idx_count);
        _cull_stats._shadow_drawn++;
    }
    DrawCommands::UnbindVAO();
}

void RenderSystem::PointLightShadowMappingRenderPass(ResourceManager& res_mgr, const glm::mat4& light_space_matrix, const glm::vec3& light_pos, float far_plane){
    auto shader = res_mgr.get_shader("point_shadow_map_shader");
    shader->bindShader();
    shader->setMat4("u_LightSpaceMatrix", light_space_matrix);
    shader->setVec3("u_LightPos", light_pos);
    shader->setFloat("u_FarPlane", far_plane);

    std::shared_ptr<VertexArray> current_vao = nullptr;
    for(const auto& call : _render_queue){
        if(call._vao != current_vao){
            call._vao->bind();
            current_vao = call._vao;
        }
        shader->setMat4("u_ModelMatrix", call._model_matrix);
        DrawCommands::DrawIndexed(call._idx_count);
    }
    DrawCommands::UnbindVAO();
}

void RenderSystem::geometryPass(ResourceManager& res_mgr){
    std::sort(_render_queue.begin(), _render_queue.end(), [](const RenderCall& a, const RenderCall& b){
        // Next we're gonna sort by materials if the shaders are same
        if(a._material_id != b._material_id){
            return a._material_id < b._material_id;
        }
        // Now if both shader and material are same, we'll sort by the vao
        return a._vao < b._vao;
    });

    auto gbuffer = res_mgr.get_shader("geometry_buffer");
    gbuffer->bindShader();

    uint32_t current_material_id = std::numeric_limits<uint32_t>::max();
    // Here, I'm just populating the gbuffer shader with required data
    for(const auto& call : _render_queue) {
        if(call._material_id != current_material_id) {
            const Material& mat = res_mgr.get_material(call._material_id);
            mat.Apply(res_mgr, gbuffer);
            current_material_id = call._material_id;
        }
        gbuffer->setMat4("u_ModelMatrix", call._model_matrix);
        gbuffer->setInt("u_EntityID", static_cast<int>(call._entity_id));
        gbuffer->setInt("u_IsDynamic", call._is_dynamic);

        DrawCommands::DrawIndexed(call._vao, call._idx_count);
    }
}

void RenderSystem::lightingPass(ResourceManager& res_mgr, const SceneData& scene_data, bool use_pbr){
    // This is for the directional light.
    LightBufferData lightData{};
    lightData._directional_light._direction = scene_data._directional_light._direction;
    lightData._directional_light._enabled = scene_data._directional_light._enabled ? 1 : 0; // lol
    lightData._directional_light._color = scene_data._directional_light._color;
    lightData._directional_light._ambient = scene_data._directional_light._ambient;
    lightData._directional_light._diffuse = scene_data._directional_light._diffuse;
    lightData._directional_light._specular = scene_data._directional_light._specular;
    lightData._directional_light._light_space_matrix = CalculateLightSpaceMatrix(scene_data._directional_light, scene_data._camera);

    // Now moving to the spot lights
    for(int i = 0; i < 4; i++){
        if(i < scene_data._spot_lights.size()) {
            lightData._spot_lights[i]._position = scene_data._spot_lights[i]._position;
            lightData._spot_lights[i]._enabled = scene_data._spot_lights[i]._enabled ? 1 : 0;
            lightData._spot_lights[i]._direction= scene_data._spot_lights[i]._direction;
            lightData._spot_lights[i]._color = scene_data._spot_lights[i]._color;
            lightData._spot_lights[i]._constant = scene_data._spot_lights[i]._constant;
            lightData._spot_lights[i]._linear = scene_data._spot_lights[i]._linear;
            lightData._spot_lights[i]._quadratic= scene_data._spot_lights[i]._quadratic;
            lightData._spot_lights[i]._ambient = scene_data._spot_lights[i]._ambient;
            lightData._spot_lights[i]._diffuse = scene_data._spot_lights[i]._diffuse;
            lightData._spot_lights[i]._specular = scene_data._spot_lights[i]._specular;

            // Pre-calculate cosines on the CPU so your fragment shader stays blazing fast!
            lightData._spot_lights[i]._inner_cutoff = glm::cos(glm::radians(scene_data._spot_lights[i]._inner_cutoff));
            lightData._spot_lights[i]._outer_cutoff = glm::cos(glm::radians(scene_data._spot_lights[i]._outer_cutoff));

            // Leave space matrix placeholder for spotlight shadow maps later
            lightData._spot_lights[i]._light_space_matrix = scene_data._spot_lights[i]._light_space_matrix;
        } else {
            lightData._spot_lights[i]._enabled = 0U;
        }
    }
    for(int i = 0; i < 4; i++){
        if(i < scene_data._point_lights.size()){
            const auto& pl = scene_data._point_lights[i];
            lightData._point_lights[i]._position  = pl._position;
            lightData._point_lights[i]._enabled   = pl._enabled ? 1 : 0;
            lightData._point_lights[i]._color     = pl._color;
            lightData._point_lights[i]._constant  = pl._constant;
            lightData._point_lights[i]._linear    = pl._linear;
            lightData._point_lights[i]._quadratic = pl._quadratic;
            lightData._point_lights[i]._ambient   = pl._ambient;
            lightData._point_lights[i]._diffuse   = pl._diffuse;
            lightData._point_lights[i]._specular  = pl._specular;
            lightData._point_lights[i]._far_plane = pl._far_plane;
        }else{
            lightData._point_lights[i]._enabled = 0U;
        }
    }

    _lights_ubo->setData(&lightData, sizeof(LightBufferData));

    // Binding the deferred lighting shader here
    auto dShader = use_pbr ? res_mgr.get_shader("default_shader_deferred_cook_torrance"): res_mgr.get_shader("default_shader_deferred");
    dShader->bindShader();
        // Binding the global lighting related data
        if(scene_data._directional_shadow_map_id){
            GeneralRenderCalls::bindTexture(scene_data._directional_shadow_map_id, TextureSlots::REV_SHADOWMAP_DIRECTIONAL);
            dShader->setInt("u_ShadowMap", TextureSlots::REV_SHADOWMAP_DIRECTIONAL);
        }
        if(scene_data._spot_shadow_map_id){
            GeneralRenderCalls::bindTexture(scene_data._spot_shadow_map_id, TextureSlots::REV_SHADOWMAP_SPOTLIGHT);
            dShader->setInt("u_ShadowMaps_SpotLight", TextureSlots::REV_SHADOWMAP_SPOTLIGHT);
        }
        if(scene_data._point_shadow_map_id){
            GeneralRenderCalls::bindTexture(scene_data._point_shadow_map_id, TextureSlots::REV_SHADOWMAP_POINTLIGHT);
            dShader->setInt("u_ShadowMaps_PointLight", TextureSlots::REV_SHADOWMAP_POINTLIGHT);
        }

        dShader->setInt("u_Skybox", TextureSlots::REV_ENVIRONMENT_SKYBOX);
        GeneralRenderCalls::draw_full_screen_quad();

}

// Modified particle Pass
void RenderSystem::particlePass(ResourceManager& res_mgr, const Camera3D& camera, const std::vector<ParticleSystem*>& systems){
    if(systems.empty()) return;

    uint32_t curr_shader_id = std::numeric_limits<uint32_t>::max();
    for(auto* sys : systems){
        if(sys->GetStagingBuffer().empty()) continue;
        uint32_t shader_id = sys->GetShaderID();
        if(shader_id != curr_shader_id){
            if(curr_shader_id != std::numeric_limits<uint32_t>::max()){
                _particle_renderer->EndParticleRendering();
            }

            auto shader = res_mgr.get_shader(shader_id);
            _particle_renderer->SetParticleShader(shader);
            _particle_renderer->BeginParticleRendering(camera);
            curr_shader_id = shader_id;
        }

        _particle_renderer->DrawParticles(sys->GetStagingBuffer(), sys->IsAdditive());
    }
    if (curr_shader_id != std::numeric_limits<uint32_t>::max()) {
        _particle_renderer->EndParticleRendering();
    }
}

// Voxelization passes
// static geometry voxelization pass
void RenderSystem::voxelizeStaticScene(ResourceManager &res_mgr, int _viewportx, int _viewporty){
    auto _voxelShader = res_mgr.get_shader("voxelization_shader");
    // glClearTexImage(_voxelTexture3D, 0, GL_RGBA, GL_FLOAT, nullptr);
    GeneralRenderCalls::clearImage3D(_voxelConfig._texture3D);
    GeneralRenderCalls::beginVoxelizationPass(_voxelConfig._resolution);
    _voxelShader->bindShader();
    _voxelShader->setVec3("u_GridMin", _voxelConfig._gridMin);
    _voxelShader->setVec3("u_GridMax", _voxelConfig._gridMax);
    _voxelShader->setInt("u_VoxelResolution", _voxelConfig._resolution);

    GeneralRenderCalls::bindImageTexture(0, _voxelConfig._texture3D, ImageAccess::REV_WRITE_ONLY);

    for(const auto& call : _render_queue){
        if(call._is_dynamic) continue;
        _voxelShader->setMat4("u_Model", call._model_matrix);
        auto mat = res_mgr.get_material(call._material_id);
        mat.Apply(res_mgr, _voxelShader);

        DrawCommands::DrawIndexed(call._vao, call._idx_count);
    }
    GeneralRenderCalls::endVoxelizationPass(_viewportx, _viewporty);
}

glm::mat4 RenderSystem::CalculateLightSpaceMatrix(const DirectionalLightComponent& dirLight, const Camera3D& cam){
    glm::mat4 lightProj = glm::ortho(-50.0F, 50.0F, -50.0F, 50.0F, 0.1F, 100.0F);

    glm::vec3 lightPos = cam.getViewPos() - (glm::normalize(dirLight._direction) * 20.0F);
    glm::mat4 lightView = glm::lookAt(lightPos, cam.getViewPos(), glm::vec3(0.0f, 1.0f, 0.0f));

    return lightProj * lightView;
}

glm::mat4 RenderSystem::CalculateLightSpaceMatrix(const SpotLightComponent& sptLight, const Camera3D& cam){
    glm::mat4 lightProj = glm::perspective(glm::radians(90.0F), 1.0F, 1.0F, 50.0F);
    glm::vec3 upVector = glm::vec3(0.0F, 1.0F, 0.0F);

    // So when I tried to use this function for lights that were not completely antiparallel to the upVector, it would work
    // but without this part, shadows would completely vanish when the light source's direction was completely antiparallel. Why? Look at the devlog entry for 14 June, 2026
    if (glm::abs(sptLight._direction.y) > 0.999F) {
        upVector = glm::vec3(0.0F, 0.0F, 1.0F);
    }
    glm::mat4 lightView = glm::lookAt(sptLight._position, sptLight._position+sptLight._direction, upVector);
    glm::mat4 lightSpaceMat = lightProj * lightView;

    return lightSpaceMat;
}

std::array<glm::mat4, 6> RenderSystem::CalculatePointLightSpaceMatrices(const PointLightComponent& light, float far_plane){
    const float near_plane =0.5F;
    glm::mat4 shadow_proj = glm::perspective(glm::radians(90.0F), 1.0f, near_plane, far_plane);

    const glm::vec3& pos = light._position;

    return {
        shadow_proj * glm::lookAt(pos, pos + glm::vec3( 1.0f,  0.0f,  0.0f), glm::vec3(0.0f, -1.0f,  0.0f)), // +X
        shadow_proj * glm::lookAt(pos, pos + glm::vec3(-1.0f,  0.0f,  0.0f), glm::vec3(0.0f, -1.0f,  0.0f)), // -X
        shadow_proj * glm::lookAt(pos, pos + glm::vec3( 0.0f,  1.0f,  0.0f), glm::vec3(0.0f,  0.0f,  1.0f)), // +Y
        shadow_proj * glm::lookAt(pos, pos + glm::vec3( 0.0f, -1.0f,  0.0f), glm::vec3(0.0f,  0.0f, -1.0f)), // -Y
        shadow_proj * glm::lookAt(pos, pos + glm::vec3( 0.0f,  0.0f,  1.0f), glm::vec3(0.0f, -1.0f,  0.0f)), // +Z
        shadow_proj * glm::lookAt(pos, pos + glm::vec3( 0.0f,  0.0f, -1.0f), glm::vec3(0.0f, -1.0f,  0.0f))  // -Z
    };
}

void RenderSystem::ClearRenderQueue(){
    _render_queue.clear();
    _cull_stats = {};
}

bool RenderSystem::AnyCasterInSphere(const glm::vec3 &center, float radius) const{
    for(const auto& call : _render_queue){
        if(SphereIntersectsAABB(center, radius, call._world_aabb)){
            return true;
        }
    }
    return false;
}
