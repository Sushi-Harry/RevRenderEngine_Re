#include "core/application.hpp"
#include "core/utilities.hpp"
#include "ecs/render_buffer_data.hpp"
#include "renderer/renderer.hpp"
#include "renderer/render_system.hpp"
#include "renderer/render_calls.hpp"
#include "renderer/material.hpp"
#include "renderer/culling.hpp"
#include "renderer/ssbo.hpp"
#include <cstring>
#include <filesystem>
#include "renderer/dispatch_indirect_buffer.hpp"

#define CHECK_GL(msg) { \
    GLenum err; \
    while ((err = glGetError()) != GL_NO_ERROR) \
        std::cout << "[GL ERROR] " << msg << " -> 0x" << std::hex << err << std::dec << "\n"; \
}

// For these 2 function, all credit goes to gemini. I could never think of such a random hash function
static void hashCombine(size_t& seed, size_t value) {
    seed ^= value + 0x9e3779b97f4a7c15ULL + (seed << 6) + (seed >> 2);
}

static void hashFloat(size_t& seed, float f) {
    uint32_t bits;
    std::memcpy(&bits, &f, sizeof(bits));
    hashCombine(seed, std::hash<uint32_t>{}(bits));
}

void RenderSystem::Init(){
    _camera_ubo = UniformBuffer::Create(sizeof(CameraBufferData), 0);
    _lights_ubo = UniformBuffer::Create(sizeof(LightBufferData), 1);
    _particle_renderer = ParticleRenderer::Create(1000);

    // Voxelization setup
    // 256000 voxels (~8MB)
    struct PackedVoxel{
        glm::ivec4 coord;
        glm::vec4 albedo;
        glm::vec4 normal;
    };
    // Required textures
    _voxelConfig._texture3D = GeneralRenderCalls::createTexture3D(_voxelConfig._resolution);
    _voxelConfig._staticTexture3D = GeneralRenderCalls::createTexture3D(_voxelConfig._resolution);
    _voxelConfig._radianceTexture3D = GeneralRenderCalls::createTexture3D(_voxelConfig._resolution);
    _voxelConfig._normalTexture3D = GeneralRenderCalls::createTexture3D(_voxelConfig._resolution);
    _voxelConfig._staticNormalTexture3D = GeneralRenderCalls::createTexture3D(_voxelConfig._resolution);

    constexpr uint32_t MAX_VOXELS = 262144;
    _voxelConfig._voxel_ssbo = ShaderStorageBuffer::Create(MAX_VOXELS * sizeof(PackedVoxel));

    uint32_t zero = 0;
    _voxelConfig._voxel_counter_ssbo = ShaderStorageBuffer::Create(sizeof(uint32_t), &zero);

    _voxelConfig._dispatch_indirect_buffer = DispatchIndirectBuffer::Create({1, 1, 1});
    // Voxel debugging setup
    _debug_voxel_vao = VertexArray::Create();
    float cubeVertices[] = {
        // Back face (-Z)
        -0.5f, -0.5f, -0.5f,
        0.5f,  0.5f, -0.5f,
        0.5f, -0.5f, -0.5f,
        0.5f,  0.5f, -0.5f,
        -0.5f, -0.5f, -0.5f,
        -0.5f,  0.5f, -0.5f,

        // Front face (+Z)
        -0.5f, -0.5f,  0.5f,
        0.5f, -0.5f,  0.5f,
        0.5f,  0.5f,  0.5f,
        0.5f,  0.5f,  0.5f,
        -0.5f,  0.5f,  0.5f,
        -0.5f, -0.5f,  0.5f,

        // Left face (-X)
        -0.5f,  0.5f,  0.5f,
        -0.5f,  0.5f, -0.5f,
        -0.5f, -0.5f, -0.5f,
        -0.5f, -0.5f, -0.5f,
        -0.5f, -0.5f,  0.5f,
        -0.5f,  0.5f,  0.5f,

        // Right face (+X)
        0.5f,  0.5f,  0.5f,
        0.5f, -0.5f, -0.5f,
        0.5f,  0.5f, -0.5f,
        0.5f, -0.5f, -0.5f,
        0.5f,  0.5f,  0.5f,
        0.5f, -0.5f,  0.5f,

        // Bottom face (-Y)
        -0.5f, -0.5f, -0.5f,
        0.5f, -0.5f, -0.5f,
        0.5f, -0.5f,  0.5f,
        0.5f, -0.5f,  0.5f,
        -0.5f, -0.5f,  0.5f,
        -0.5f, -0.5f, -0.5f,

        // Top face (+Y)
        -0.5f,  0.5f, -0.5f,
        0.5f,  0.5f,  0.5f,
        0.5f,  0.5f, -0.5f,
        0.5f,  0.5f,  0.5f,
        -0.5f,  0.5f, -0.5f,
        -0.5f,  0.5f,  0.5f
    };
    auto vbo = VertexBuffer::Create(cubeVertices, sizeof(cubeVertices), BufferUsageType::STATIC);
    vbo->setLayout({
    {"aPos", ShaderDataType::FLOAT3}
    });
    _debug_voxel_vao->addVertexBuffer(vbo);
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

void RenderSystem::uploadLightsUBO(const SceneData &scene_data){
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
}

void RenderSystem::lightingPass(ResourceManager& res_mgr, const SceneData& scene_data, bool use_pbr, const ReflectionProbe& probe){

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
    GeneralRenderCalls::bindTexture(_voxelConfig._radianceTexture3D, TextureSlots::REV_MISC_TEXTURE_SLOT);
    dShader->setInt("u_RadianceGrid", TextureSlots::REV_MISC_TEXTURE_SLOT);
    dShader->setVec3("u_GridMin", _voxelConfig._gridMin);
    dShader->setVec3("u_GridMax", _voxelConfig._gridMax);
    dShader->setInt("u_VoxelResolution", _voxelConfig._resolution);
    dShader->setFloat("u_GIIntensity", _voxelConfig._GIIntensity);
    GeneralRenderCalls::bindTexture(probe._cubemap_id, TextureSlots::REV_REFLECTION_PROBE);
    dShader->setInt("u_ReflectionProbe", TextureSlots::REV_REFLECTION_PROBE);
    dShader->setVec3("u_ProbePos", probe._position);
    dShader->setVec3("u_ProbeBoxMin", probe._boxMin);
    dShader->setVec3("u_ProbeBoxMax", probe._boxMax);
    GeneralRenderCalls::draw_full_screen_quad();
}

void RenderSystem::resizeVoxelGrid(int newRes){
    if (newRes == _voxelConfig._resolution) return;

    GeneralRenderCalls::deleteTexture3D(_voxelConfig._texture3D);
    GeneralRenderCalls::deleteTexture3D(_voxelConfig._staticTexture3D);
    GeneralRenderCalls::deleteTexture3D(_voxelConfig._normalTexture3D);
    GeneralRenderCalls::deleteTexture3D(_voxelConfig._staticNormalTexture3D);
    GeneralRenderCalls::deleteTexture3D(_voxelConfig._radianceTexture3D);

    _voxelConfig._resolution = newRes;
    _voxelConfig._texture3D = GeneralRenderCalls::createTexture3D(newRes);
    _voxelConfig._staticTexture3D = GeneralRenderCalls::createTexture3D(newRes);
    _voxelConfig._normalTexture3D = GeneralRenderCalls::createTexture3D(newRes);
    _voxelConfig._staticNormalTexture3D = GeneralRenderCalls::createTexture3D(newRes);
    _voxelConfig._radianceTexture3D = GeneralRenderCalls::createTexture3D(newRes);

    _voxelConfig._dirty = true;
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
    GeneralRenderCalls::clearImage3D(_voxelConfig._staticTexture3D);
    GeneralRenderCalls::clearImage3D(_voxelConfig._staticNormalTexture3D);
    GeneralRenderCalls::beginVoxelizationPass(_voxelConfig._resolution);
    _voxelShader->bindShader();
    _voxelShader->setVec3("u_GridMin", _voxelConfig._gridMin);
    _voxelShader->setVec3("u_GridMax", _voxelConfig._gridMax);
    _voxelShader->setInt("u_VoxelResolution", _voxelConfig._resolution);

    GeneralRenderCalls::bindImageTexture(0, _voxelConfig._staticTexture3D, ImageAccess::REV_WRITE_ONLY);
    GeneralRenderCalls::bindImageTexture(1, _voxelConfig._staticNormalTexture3D, ImageAccess::REV_WRITE_ONLY);

    for(const auto& call : _render_queue){
        if(call._is_dynamic) continue;
        _voxelShader->setMat4("u_Model", call._model_matrix);
        auto mat = res_mgr.get_material(call._material_id);
        mat.Apply(res_mgr, _voxelShader);

        DrawCommands::DrawIndexed(call._vao, call._idx_count);
    }
    GeneralRenderCalls::endVoxelizationPass(_viewportx, _viewporty);
}

void RenderSystem::compactVoxels(ResourceManager &res_mgr){
    auto compactShader = res_mgr.get_shader("voxel_compact_shader");

    // Reset the occupied count to 0
    uint32_t zero = 0;
    _voxelConfig._voxel_counter_ssbo->setData(&zero, sizeof(uint32_t));

    // bind the shader and set uniforms
    compactShader->bindShader();
    compactShader->setInt("u_VoxelResolution", _voxelConfig._resolution);

    // Binding the 3d voxel grid (read only) and the SSBOs
    GeneralRenderCalls::bindImageTexture(0, _voxelConfig._texture3D, ImageAccess::REV_READ_ONLY);
    GeneralRenderCalls::bindImageTexture(1, _voxelConfig._normalTexture3D, ImageAccess::REV_READ_ONLY);
    _voxelConfig._voxel_ssbo->bind(1);
    _voxelConfig._voxel_counter_ssbo->bind(2);

    // Dispatch (ceil(resolution / 8) per axis) + barrier
    uint32_t groups = (_voxelConfig._resolution + 7) / 8;
    GeneralRenderCalls::dispatchCompute(groups, groups, groups);
}

void RenderSystem::SetVoxelizationDirty(){
    _voxelConfig._dirty = true;
    for (auto& c : _point_shadow_cache) c._dirty = true;
}

void RenderSystem::voxelizeDynamicScene(ResourceManager &res_mgr, int _viewportx, int _viewporty){
    bool hasDynamic = false;
    for(const auto& call : _render_queue){
        if(call._is_dynamic){
            hasDynamic = true;
            break;
        }
    }
    if (!hasDynamic && !_voxelConfig._dirty) return;
    _voxelConfig._hasDynamicObjects = hasDynamic;

    // Copying the data from _staticTexture3D to _texture3D
    GeneralRenderCalls::copyImage3D(
        _voxelConfig._staticTexture3D,
        _voxelConfig._texture3D,
        _voxelConfig._resolution
    );
    GeneralRenderCalls::copyImage3D(
        _voxelConfig._staticNormalTexture3D,
        _voxelConfig._normalTexture3D,
        _voxelConfig._resolution
    );

    if(!hasDynamic) return;

    // drawing the dynamic objects on the working grid
    auto voxelShader = res_mgr.get_shader("voxelization_shader");
    GeneralRenderCalls::beginVoxelizationPass(_voxelConfig._resolution);
    voxelShader->bindShader();

    voxelShader->setVec3("u_GridMin", _voxelConfig._gridMin);
    voxelShader->setVec3("u_GridMax", _voxelConfig._gridMax);
    voxelShader->setInt("u_VoxelResolution", _voxelConfig._resolution);
    GeneralRenderCalls::bindImageTexture(0, _voxelConfig._texture3D, ImageAccess::REV_WRITE_ONLY);
    GeneralRenderCalls::bindImageTexture(1, _voxelConfig._normalTexture3D, ImageAccess::REV_WRITE_ONLY);

    for(const auto& call : _render_queue){
        if(!call._is_dynamic) continue;
        voxelShader->setMat4("u_Model", call._model_matrix);
        auto mat = res_mgr.get_material(call._material_id);
        mat.Apply(res_mgr, voxelShader);
        DrawCommands::DrawIndexed(call._vao, call._idx_count);
    }
    GeneralRenderCalls::endVoxelizationPass(_viewportx, _viewporty);
}

void RenderSystem::drawVoxelDebug(ResourceManager &res_mgr, const Camera3D &camera){
    uint32_t occupiedCnt = 0;
    _voxelConfig._voxel_counter_ssbo->getData(&occupiedCnt, sizeof(uint32_t));
    _voxelConfig._occupiedCount = occupiedCnt;
    if (occupiedCnt == 0) return;
    if (_voxelConfig._occupiedCount == 0) return;

    _debug_voxel_vao->bind();
    auto shader = res_mgr.get_shader("voxel_debug_shader");
    shader->bindShader();
    shader->setMat4("u_ViewProjection", camera.getViewProjMatrix());
    shader->setVec3("u_GridMin", _voxelConfig._gridMin);
    shader->setVec3("u_GridMax", _voxelConfig._gridMax);
    shader->setInt("u_VoxelResolution", _voxelConfig._resolution);

    GeneralRenderCalls::bindImageTexture(0, _voxelConfig._radianceTexture3D, ImageAccess::REV_READ_ONLY);
    _voxelConfig._voxel_ssbo->bind(1);
    // _debug_voxel_vao->bind();
    glDrawArraysInstanced(GL_TRIANGLES, 0, 36, _voxelConfig._occupiedCount);
}

bool RenderSystem::CheckStaticSceneDirty(){
    size_t currentHash = 0;
    for(const auto& call : _render_queue){
        if(call._is_dynamic || call._is_transparent) continue;
        hashCombine(currentHash, static_cast<uint32_t>(call._entity_id));
        hashCombine(currentHash, call._material_id);

        // Full model matrix (catches translation, rotation, and scale)
        const float* m = &call._model_matrix[0][0];
        for (int i = 0; i < 16; ++i) {
            hashFloat(currentHash, m[i]);
        }
    }

    // Also include voxel grid settings so resizing/moving the grid triggers a rebuild
    hashFloat(currentHash, _voxelConfig._gridMin.x);
    hashFloat(currentHash, _voxelConfig._gridMin.y);
    hashFloat(currentHash, _voxelConfig._gridMin.z);
    hashFloat(currentHash, _voxelConfig._gridMax.x);
    hashFloat(currentHash, _voxelConfig._gridMax.y);
    hashFloat(currentHash, _voxelConfig._gridMax.z);
    hashCombine(currentHash, static_cast<size_t>(_voxelConfig._resolution));

    if (currentHash != _voxelConfig._lastStaticHash) {
        std::cout << "[VXGI] Dirty! old=" << _voxelConfig._lastStaticHash
                << " new=" << currentHash << "\n";
        _voxelConfig._lastStaticHash = currentHash;
        _voxelConfig._dirty = true;
    }

    return _voxelConfig._dirty;
}

void RenderSystem::injectLight(ResourceManager& res_mgr, const SceneData& scene_data){

    auto buildIndirectShader = res_mgr.get_shader("build_indirect_shader");
    buildIndirectShader->bindShader();
    _voxelConfig._voxel_counter_ssbo->bind(0);
    _voxelConfig._dispatch_indirect_buffer->bindAsSSBO(1);
    GeneralRenderCalls::dispatchCompute(1, 1, 1);
    // need to find a way to rip this line out of here
    glMemoryBarrier(GL_COMMAND_BARRIER_BIT | GL_SHADER_STORAGE_BARRIER_BIT);
    // Clearing the previous frame's radiance
    GeneralRenderCalls::clearImage3D(_voxelConfig._radianceTexture3D);

    // setting uniforms for the injection shader
    auto injectionShader = res_mgr.get_shader("voxel_light_injection_shader");
    injectionShader->bindShader();
    if (scene_data._directional_shadow_map_id) {
        GeneralRenderCalls::bindTexture(scene_data._directional_shadow_map_id, TextureSlots::REV_SHADOWMAP_DIRECTIONAL);
        injectionShader->setInt("u_ShadowMap", TextureSlots::REV_SHADOWMAP_DIRECTIONAL);
    }
    if (scene_data._spot_shadow_map_id) {
        GeneralRenderCalls::bindTexture(scene_data._spot_shadow_map_id, TextureSlots::REV_SHADOWMAP_SPOTLIGHT);
        injectionShader->setInt("u_ShadowMaps_SpotLight", TextureSlots::REV_SHADOWMAP_SPOTLIGHT);
    }
    if (scene_data._point_shadow_map_id) {
        GeneralRenderCalls::bindTexture(scene_data._point_shadow_map_id, TextureSlots::REV_SHADOWMAP_POINTLIGHT);
        injectionShader->setInt("u_ShadowMaps_PointLight", TextureSlots::REV_SHADOWMAP_POINTLIGHT);
    }
    injectionShader->setVec3("u_GridMin", _voxelConfig._gridMin);
    injectionShader->setVec3("u_GridMax", _voxelConfig._gridMax);
    injectionShader->setInt("u_VoxelResolution", _voxelConfig._resolution);

    // bindign the texture
    GeneralRenderCalls::bindImageTexture(0, _voxelConfig._radianceTexture3D, ImageAccess::REV_WRITE_ONLY);
    _voxelConfig._voxel_ssbo->bind(1);
    _voxelConfig._voxel_counter_ssbo->bind(2);

    // Dispatching compute
    _voxelConfig._dispatch_indirect_buffer->bind();
    GeneralRenderCalls::dispatchComputeIndirect(0);
    _voxelConfig._dispatch_indirect_buffer->unbind();
    GeneralRenderCalls::generateMipmaps3D(_voxelConfig._radianceTexture3D);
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

void RenderSystem::forwardLitPass(ResourceManager &res_mgr, const SceneData& scene_data, const glm::mat4 &view, const glm::mat4 &proj, const glm::vec3& probe_pos){
    CameraBufferData probeCam{};
    probeCam.View = view;
    probeCam.Projection = proj;
    probeCam.ViewProjection = proj * view;
    probeCam.ViewPosition = probe_pos;
    _camera_ubo->setData(&probeCam, sizeof(CameraBufferData));
    auto shader = res_mgr.get_shader("forward_pbr_probe");
    shader->bindShader();

    if (scene_data._directional_shadow_map_id) {
        GeneralRenderCalls::bindTexture(scene_data._directional_shadow_map_id, TextureSlots::REV_SHADOWMAP_DIRECTIONAL);
        shader->setInt("u_ShadowMap", TextureSlots::REV_SHADOWMAP_DIRECTIONAL);
    }
    if (scene_data._spot_shadow_map_id) {
        GeneralRenderCalls::bindTexture(scene_data._spot_shadow_map_id, TextureSlots::REV_SHADOWMAP_SPOTLIGHT);
        shader->setInt("u_ShadowMaps_SpotLight", TextureSlots::REV_SHADOWMAP_SPOTLIGHT);
    }
    if (scene_data._point_shadow_map_id) {
        GeneralRenderCalls::bindTexture(scene_data._point_shadow_map_id, TextureSlots::REV_SHADOWMAP_POINTLIGHT);
        shader->setInt("u_ShadowMaps_PointLight", TextureSlots::REV_SHADOWMAP_POINTLIGHT);
    }

    Frustum face_frustum = Frustum::FromMatrix(probeCam.ViewProjection);

    uint32_t current_material_id = std::numeric_limits<uint32_t>::max();
    std::cout << "[Probe] queue size = " << _render_queue.size()
          << ", shader = " << shader->getName() << "\n";
    for(const auto& call : _render_queue){
        // if(!face_frustum.IntersectsAABB(call._world_aabb)) continue;

        if (call._material_id != current_material_id) {
            const Material& mat = res_mgr.get_material(call._material_id);
            mat.Apply(res_mgr, shader);
            current_material_id = call._material_id;
        }
        shader->setMat4("u_ModelMatrix", call._model_matrix);
        DrawCommands::DrawIndexed(call._vao, call._idx_count);
    }

    CameraBufferData mainCam{};
    mainCam.View = scene_data._camera.getViewMatrix();
    mainCam.Projection = scene_data._camera.getProjectionMatrix();
    mainCam.ViewProjection = scene_data._camera.getViewProjMatrix();
    mainCam.ViewPosition = scene_data._camera.getViewPos();
    _camera_ubo->setData(&mainCam, sizeof(CameraBufferData));
}
